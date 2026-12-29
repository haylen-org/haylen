#include "3d/animation/AnimatorComponent3D.hpp"

#include <algorithm>
#include <array>
#include <bit>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <exception>
#include <format>
#include <iterator>
#include <memory>
#include <optional>
#include <ranges>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "3d/animation/PoseBlend3D.hpp"
#include "core/VariantJson.hpp"
#include "haylen/3d/animation/ModifierPose3D.hpp"
#include "haylen/3d/animation/Track3D.hpp"
#include "haylen/3d/nodes/NodeTree3D.hpp"
#include "haylen/3d/nodes/OriginShift3D.hpp"
#include "haylen/animation/Playhead.hpp"
#include "haylen/core/Fnv1a.hpp"
#include "haylen/core/Variant.hpp"
#include "haylen/math/Color.hpp"
#include "haylen/math/Quat.hpp"
#include "haylen/math/Transform3D.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/math/Vec3.hpp"
#include "haylen/math/Vec4.hpp"
#include "haylen/nodes/ComponentStore.hpp"

namespace haylen::animation3d {

AnimatorComponent3D::AnimatorComponent3D(core::TypeRegistry& types, const animation::AnimationPlugin& animationPlugin, core::JobSystem* jobSystem) : ComponentType(types.add<Animator>()), animation(animationPlugin), jobs(jobSystem) {}

void AnimatorComponent3D::Animator::describe(core::TypeBuilder<Animator>& type) {
    const core::TypeDescriptor::PropertyOptions saved{.flags = {.serialize = true, .inspect = true}};
    type.name("AnimatorComponent3D");
    type.defaults();
    type.property<&Animator::getClip, &Animator::setClip>("clip", saved);
    type.property<&Animator::getTime, &Animator::setTime>("time", {.flags = saved.flags, .unit = "seconds"});
    type.property<&Animator::getSpeed, &Animator::setSpeed>("speed", saved);
    type.property<&Animator::getLoop, &Animator::setLoop>("loop", saved);
    type.property<&Animator::isPaused, &Animator::setPaused>("paused", saved);
    type.property<&Animator::isHolding, &Animator::setHolding>("holding", saved);
}

AnimatorComponent3D::Target AnimatorComponent3D::find(const nodes::Component& component) {
    const nodes::Node& node = component.getNode();
    const nodes::ComponentStore::Place place = node.getTree().getComponents().locate(node, *component.getType());
    auto& pool = static_cast<Pool&>(place.pool);
    return {.pool = pool, .animator = pool.at(place.index)};
}

core::Connection AnimatorComponent3D::listen(const nodes::Component& component, std::string_view event, nodes::ComponentEvents::Slot slot, nodes::ComponentEvents::Options options) const {
    Animator3D animator(component);
    const animation::AnimatorEvent kind = nodes::ComponentEvents::read<animation::AnimatorEvent>(*this, event);
    // clang-format off
    auto typed = [slot = std::move(slot)](const animation::Event& fired) {
        slot(core::Variant::fromMap({{"name", core::Variant::of(fired.name)}, {"time", core::Variant::of(fired.time)}, {"data", core::VariantJson::fromJson(fired.data)}}));
    };
    // clang-format on
    auto typedOptions = nodes::ComponentEvents::convert<const animation::Event&>(std::move(options));
    return kind == animation::AnimatorEvent::Event ? animator.onEvent(std::move(typed), std::move(typedOptions)) : animator.onComplete(std::move(typed), std::move(typedOptions));
}

std::unique_ptr<nodes::ComponentPool> AnimatorComponent3D::createPool(nodes::NodeTree& tree) const {
    return std::make_unique<Pool>(*this, static_cast<nodes3d::NodeTree3D&>(tree), queue);
}

void AnimatorComponent3D::startPhase(nodes::Phase, float seconds) const {
    core::FailureList failures;
    std::vector<std::shared_ptr<Blending>> asked = std::exchange(queue->blends, {});
    for (const std::shared_ptr<Blending>& blending : asked) {
        failures.attempt([&blending, seconds] { runBlend(*blending, seconds); });
    }

    asked.clear();
    queue->blends = std::move(asked);
    failures.raise();
}

// A blend that its animator replaced, or whose animator left, while a blend node ran asks nothing more and changes no layer.
void AnimatorComponent3D::runBlend(Blending& blending, float deltaSeconds) {
    if (blending.animator == nullptr) {
        return;
    }

    const Animator& asker = *blending.animator;
    if (blending.node.lifetime.isEnded()) {
        throw std::logic_error(std::format("The blend node \"{}\" left its registry while the animator of \"{}\" still blended with it. Remove a blend node once the animators that blend with it ended.", blending.node.name, asker.node.getPath()));
    }

    blending.node.client.evaluate({.tree = asker.node.getTree().getKey(), .node = asker.node.getKey(), .parameter = asker.blendParameter, .deltaSeconds = deltaSeconds, .count = static_cast<std::uint32_t>(blending.weights.size()), .weights = blending.view.handle()});
    if (blending.animator == nullptr) {
        return;
    }

    Animator& animator = *blending.animator;
    for (std::size_t index = 0; index < blending.weights.size(); ++index) {
        const float weight = blending.weights[index];
        const std::string& name = animator.blend->layers[index];
        if (!(weight >= 0.0F && weight <= 1.0F)) {
            throw std::logic_error(std::format("The blend node \"{}\" gave the layer \"{}\" the weight {}, while a weight is from 0 to 1.", blending.node.name, name, weight));
        }

        Layer& layer = animator.getLayer(name);
        layer.settings.weight = weight;
        layer.target = weight;
        layer.rate = 0.0F;
    }
}

// A property may belong to an animator and a track of a plugin may run code of the app, and both may start another clip or remove an animator, so nothing walks the animators or their tracks while they take their values. A value that fails keeps no other from its place.
void AnimatorComponent3D::finishPhase(nodes::Phase, float) const {
    core::FailureList failures;
    writeProperties(failures);
    writeTracks(failures);
    failures.raise();
}

void AnimatorComponent3D::writeProperties(core::FailureList& failures) const {
    queue->writingProperties.clear();
    std::swap(queue->writingProperties, queue->propertyValues);
    const std::span<const PropertyValue> batch = queue->writingProperties;
    std::size_t first = 0;
    while (first < batch.size()) {
        std::size_t end = first + 1;
        while (end < batch.size() && batch[end].listeners == batch[first].listeners && batch[end].component == batch[first].component) {
            ++end;
        }

        writeComponent(batch.subspan(first, end - first), failures);
        first = end;
    }

    queue->writingProperties.clear();
}

// Two properties that bound each other, such as the angles of a cone, may pass through a pair that does not go together while only one of them is written, so the component checks its values once all of them are there. A write may run code of the app, which may end the animator or take the component away.
void AnimatorComponent3D::writeComponent(std::span<const PropertyValue> batch, core::FailureList& failures) const {
    queue->limitedProperties.clear();
    const PropertyValue& first = batch.front();
    for (const PropertyValue& written : batch) {
        if (!first.listeners->alive || !first.component.isValid()) {
            return;
        }

        failures.attempt([&written] { writeProperty(written); });
        if (written.limited) {
            queue->limitedProperties.push_back(written.property);
        }
    }

    if (!first.listeners->alive || !first.component.isValid()) {
        return;
    }

    // clang-format off
    failures.attempt([this, &first] {
        const nodes::Node& owner = first.component.getNode();
        const nodes::ComponentStore::Place place = owner.getTree().getComponents().locate(owner, *first.component.getType());
        if (!queue->limitedProperties.empty()) {
            place.pool.limit(place.index, queue->limitedProperties);
        }

        place.pool.apply(place.index);
    });
    // clang-format on
}

void AnimatorComponent3D::writeProperty(const PropertyValue& written) {
    const nodes::Node& owner = written.component.getNode();
    const nodes::ComponentStore::Place place = owner.getTree().getComponents().locate(owner, *written.component.getType());
    const core::TypeDescriptor& fields = written.component.getType()->getValues();
    void* object = place.pool.getValues(place.index);
    const bool mixes = written.share < 1.0F;
    fields.write(object, *written.property, mixes ? Animator::mixValue(fields.read(object, *written.property), written.value, written.share) : written.value);
}

// A track that a plugin removes while the tracks take their values hears nothing more, and an animator that still plays it fails in its next update.
void AnimatorComponent3D::writeTracks(core::FailureList& failures) const {
    queue->writingTracks.clear();
    std::swap(queue->writingTracks, queue->trackValues);
    for (const TrackValue& written : queue->writingTracks) {
        if (written.listeners->alive && !written.track->track.lifetime.isEnded()) {
            failures.attempt([&written] { written.track->track.client.apply({.tree = written.node.getTree().getKey(), .node = written.node.getKey(), .target = written.track->target, .value = written.value}); });
        }
    }

    queue->writingTracks.clear();
}

// A listener may add events for the next delivery, so the delivery walks the events that waited when it began.
void AnimatorComponent3D::deliverEvents() const {
    queue->delivering.clear();
    std::swap(queue->delivering, queue->pending);
    for (const Pending& pending : queue->delivering) {
        if (!pending.listeners->alive) {
            continue;
        }

        if (pending.event != nullptr) {
            pending.listeners->eventFired.emit(*pending.event);
        } else {
            pending.listeners->completed.emit({.time = pending.time, .name = pending.clip->getName()});
        }
    }

    queue->delivering.clear();
}

// Each animator runs its modifiers over the pose the clips wrote, in their order, and a modifier that throws leaves the pose of its animator as the clips wrote it, while the other animators go on. The listed modifiers are a copy, so a modifier that adds or removes modifiers changes the next update.
void AnimatorComponent3D::applyModifiers(const ModifierPose3D::Surroundings& around) const {
    queue->modifying.clear();
    std::swap(queue->modifying, queue->modified);
    core::FailureList failures;
    for (const std::shared_ptr<Modifiers>& modifiers : queue->modifying) {
        try {
            runModifiers(*modifiers, around);
        } catch (const std::exception&) {
            failures.add(std::current_exception());
            restoreClipped(*modifiers);
        }
    }

    queue->modifying.clear();
    failures.raise();
}

// The modifiers start from the pose that the clips wrote in this update, or else from the one they wrote last, and their own pose reaches the animator once they all ran, while the animator lives.
void AnimatorComponent3D::runModifiers(Modifiers& modifiers, ModifierPose3D::Surroundings around) {
    if (modifiers.animator == nullptr || !modifiers.animator->pose) {
        return;
    }

    Animator& animator = *modifiers.animator;
    const Pose3D& written = *animator.pose;
    const std::span<const math::Transform3D> local = written.getLocalTransforms();
    if (!modifiers.pose || modifiers.pose->getSkeletonPointer() != written.getSkeletonPointer() || modifiers.clipped.size() != local.size()) {
        modifiers.pose.emplace(written.getSkeletonPointer());
        modifiers.model.resize(local.size());
        modifiers.written = true;
    }
    if (modifiers.written) {
        modifiers.clipped.assign(local.begin(), local.end());
    }

    const std::span<math::Transform3D> moved = modifiers.pose->getLocalTransforms();
    std::ranges::copy(modifiers.clipped, moved.begin());
    modifiers.running.clear();
    for (const Modifier& entry : modifiers.entries) {
        modifiers.running.push_back({.modifier = entry.modifier, .weight = entry.weight});
    }

    // A node scaled to zero shows no bone and no place in the world lies in its space, so its pose stays as the clips wrote it.
    const math::Transform3D world{animator.node.getWorldPosition(), animator.node.getWorldRotation(), animator.node.getWorldScale()};
    modifiers.moving = false;
    if (world.scale.x == 0.0F || world.scale.y == 0.0F || world.scale.z == 0.0F) {
        modifiers.rested = true;
        publishModifiers(modifiers);
        return;
    }

    const bool rested = std::exchange(modifiers.rested, false);
    around.tree = &animator.node.getTree();
    const float deltaSeconds = modifiers.deltaSeconds;
    for (const Modifiers::Running& running : modifiers.running) {
        // A modifier may run code of the app, which may end the animator or give it another skeleton, whose bones the modifiers after it are bound to.
        if (modifiers.animator == nullptr || !animator.pose || animator.pose->getSkeletonPointer() != modifiers.pose->getSkeletonPointer()) {
            return;
        }
        if (rested) {
            running.modifier->reset();
        }
        if (running.weight <= 0.0F) {
            continue;
        }

        const bool mixes = running.weight < 1.0F;
        if (mixes) {
            modifiers.before.assign(moved.begin(), moved.end());
        }

        ModifierPose3D view(*modifiers.pose, modifiers.model, world, deltaSeconds, around);
        running.modifier->apply(view);
        modifiers.moving = modifiers.moving || running.modifier->isMoving();
        if (mixes) {
            for (std::size_t bone = 0; bone < moved.size(); ++bone) {
                moved[bone] = math::Transform3D::lerp(modifiers.before[bone], moved[bone], running.weight);
            }
        }
    }

    publishModifiers(modifiers);
}

void AnimatorComponent3D::publishModifiers(Modifiers& modifiers) {
    if (modifiers.animator == nullptr || !modifiers.animator->pose || modifiers.animator->pose->getSkeletonPointer() != modifiers.pose->getSkeletonPointer()) {
        return;
    }

    // The last modifier that left while the modifiers ran gave the pose back as the clips wrote it.
    const std::span<const math::Transform3D> moved = modifiers.pose->getLocalTransforms();
    if (modifiers.clipped.size() != moved.size()) {
        return;
    }

    std::ranges::copy(moved, modifiers.animator->pose->getLocalTransforms().begin());
    modifiers.animator->pose->computeModelMatrices();
}

void AnimatorComponent3D::restoreClipped(const Modifiers& modifiers) {
    Animator* animator = modifiers.animator;
    if (animator == nullptr || !animator->pose || !modifiers.pose || animator->pose->getSkeletonPointer() != modifiers.pose->getSkeletonPointer()) {
        return;
    }

    const std::span<math::Transform3D> local = animator->pose->getLocalTransforms();
    if (modifiers.clipped.size() == local.size()) {
        std::ranges::copy(modifiers.clipped, local.begin());
        animator->pose->computeModelMatrices();
    }
}

// What the modifiers keep in the world, such as the swing of a spring bone, moves with the origin of the tree, so no bone swings for it.
AnimatorComponent3D::Pool::Pool(const AnimatorComponent3D& animatorType, nodes3d::NodeTree3D& tree, std::shared_ptr<Queue> events) : ComponentPool(animatorType), queue(std::move(events)), animation(animatorType.animation), jobs(animatorType.jobs) {
    // clang-format off
    shifted = tree.originShifted.connect([this](const nodes3d::OriginShift3D& shift) {
        for (const std::unique_ptr<Animator>& animator : animators) {
            if (!animator->modifiers) {
                continue;
            }

            for (const Modifier& entry : animator->modifiers->entries) {
                entry.modifier->shiftOrigin(shift.offset);
            }
        }
    }, {.priority = nodes3d::NodeTree3D::kPartPriority});
    // clang-format on
}

AnimatorComponent3D::Pool::~Pool() {
    shifted.disconnect();
    for (const std::unique_ptr<Animator>& animator : animators) {
        animator->leave();
    }
}

void AnimatorComponent3D::Pool::add(const nodes::Node& node) {
    auto animator = std::make_unique<Animator>();
    animator->node = nodes3d::Node3D::from(node);
    animator->animation = &animation;
    animators.push_back(std::move(animator));
}

void AnimatorComponent3D::Pool::remove(std::size_t index) {
    animators[index]->leave();
    animators[index] = std::move(animators.back());
    animators.pop_back();
}

// The copy shares the clips and the skeleton, takes the rests that the tracks of plugins told the original, starts from the pose and the time of the original, binds the tracks to the nodes of its own subtree and blends as the original does.
void AnimatorComponent3D::Pool::copy(std::size_t index, const nodes::Node& node) {
    const Animator& source = *animators[index];
    auto animator = std::make_unique<Animator>();
    animator->node = nodes3d::Node3D::from(node);
    animator->animation = &animation;
    animator->clips = source.clips;
    animator->clip = source.clip;
    animator->options = source.options;
    animator->holding = source.holding;
    if (source.player) {
        animator->options = {.loop = source.player->getLoop(), .speed = source.player->getSpeed(), .paused = source.player->isPaused()};
    }

    animator->speedTarget = source.speedTarget;
    animator->speedRate = source.speedRate;
    animator->skeleton = source.skeleton;
    animator->pose = source.pose;

    // The modifiers stay with the original, so the copy starts from the pose that the clips wrote before them.
    if (source.modifiers && source.pose && source.modifiers->clipped.size() == source.pose->getLocalTransforms().size()) {
        std::ranges::copy(source.modifiers->clipped, animator->pose->getLocalTransforms().begin());
        animator->pose->computeModelMatrices();
    }

    animators.push_back(std::move(animator));
    Animator& made = *animators.back();
    if (source.player) {
        std::vector<std::shared_ptr<PluginTrack>> tracks;
        for (const std::shared_ptr<PluginTrack>& track : source.pluginTracks) {
            tracks.push_back(std::make_shared<PluginTrack>(*track));
        }

        made.play(source.player->getClipPointer(), std::move(tracks));
        made.player->restore(source.player->save());
    }
    for (const Layer& layer : source.layers) {
        made.layers.push_back({.name = layer.name, .settings = layer.settings, .target = layer.target, .rate = layer.rate});
        Layer& copied = made.layers.back();
        made.startLayer(copied);
        if (copied.player && layer.player) {
            copied.player->restore(layer.player->save());
        }
    }

    made.blendParameter = source.blendParameter;
    made.setBlend(source.blend);
    made.setRootMotion(source.rootMotion);
}

bool AnimatorComponent3D::Pool::isPlaying(const Animator& animator) noexcept {
    return animator.player || animator.showsTree() || std::ranges::any_of(animator.layers, [](const Layer& layer) { return layer.player != nullptr; });
}

void AnimatorComponent3D::Pool::gatherQuestions(nodes::Phase, const Batch& batch) {
    for (std::size_t index = 0; index < batch.nodes.size(); ++index) {
        const Animator& animator = *animators[index];
        if (batch.active[index] != 0 && animator.blending && isPlaying(animator)) {
            queue->blends.push_back(animator.blending);
        }
    }
}

// The nodes, the tracks of plugins and the events take their values on the frame thread in the order of the animators, while the clips of each animator move and pose apart from the others, on the job system once there are enough of them.
void AnimatorComponent3D::Pool::run(nodes::Phase, const Batch& batch) {
    const float deltaSeconds = batch.deltaSeconds;
    moving.clear();
    for (std::size_t index = 0; index < batch.nodes.size(); ++index) {
        Animator& animator = *animators[index];
        if (batch.active[index] != 0 && animator.pose && animator.modifiers && !animator.modifiers->entries.empty()) {
            animator.fadeModifiers(deltaSeconds);
            animator.modifiers->deltaSeconds = deltaSeconds;
            animator.modifiers->written = false;
            queue->modified.push_back(animator.modifiers);
        } else if (animator.modifiers) {
            animator.modifiers->rested = true;
        }

        if (batch.active[index] == 0 || !isPlaying(animator)) {
            animator.rootDelta = {};
            animator.queueRests(*queue);
            continue;
        }

        moving.push_back(index);
        if (animator.root) {
            animator.captureRoot();
        }
    }

    // clang-format off
    forEachMoving([this, deltaSeconds](std::size_t index) {
        animators[index]->advance(deltaSeconds);
        animators[index]->findPosing();
    });
    sharePoses();
    forEachMoving([this](std::size_t index) {
        Animator& animator = *animators[index];
        if (animator.posing && sources[index] == index) {
            animator.writeBones();
        }
    });
    forEachMoving([this](std::size_t index) {
        if (animators[index]->posing && sources[index] != index) {
            *animators[index]->pose = *animators[sources[index]]->pose;
        }
    });
    // clang-format on

    for (const std::size_t index : moving) {
        Animator& animator = *animators[index];
        queue->pending.insert(queue->pending.end(), animator.passed.begin(), animator.passed.end());
        animator.passed.clear();
        if (animator.modifiers && animator.pose) {
            animator.modifiers->written = true;
        }
        if (animator.root) {
            animator.moveRoot(deltaSeconds);
        }
        animator.queueRests(*queue);
        if (animator.player) {
            animator.writeNodes();
            animator.writeWeights();
            animator.queueProperties(*queue);
            animator.queueTracks(*queue);
        }
    }
}

void AnimatorComponent3D::Pool::forEachMoving(core::FunctionRef<void(std::size_t)> body) {
    if (jobs == nullptr || moving.size() < kParallelAnimators) {
        for (const std::size_t index : moving) {
            body(index);
        }
        return;
    }

    // clang-format off
    jobs->parallelFor(0, moving.size(), kParallelGrain, [this, body](std::size_t begin, std::size_t end) {
        for (std::size_t at = begin; at < end; ++at) {
            body(moving[at]);
        }
    });
    // clang-format on
}

// Sorting the keys puts the animators that share a pose next to each other, the first of them before the others, without a search for each one.
void AnimatorComponent3D::Pool::sharePoses() {
    sources.resize(animators.size());
    shared.clear();
    for (const std::size_t index : moving) {
        sources[index] = index;
        const Animator& animator = *animators[index];
        if (!animator.pose || !animator.isShareable()) {
            continue;
        }

        std::size_t root = 0;
        if (animator.root) {
            const Animator3D::RootMotion& settings = animator.root->getSettings();
            root = 1U + (settings.vertical ? 2U : 0U) + (settings.rotation ? 4U : 0U) + animator.root->getBone() * 8U;
        }
        shared.push_back({.skeleton = animator.skeleton.get(), .clip = &animator.player->getClip(), .time = animator.player->getTime(), .root = root, .animator = index});
    }

    std::sort(shared.begin(), shared.end());
    for (std::size_t at = 1; at < shared.size(); ++at) {
        if (shared[at].posesLike(shared[at - 1])) {
            sources[shared[at].animator] = sources[shared[at - 1].animator];
        }
    }
}

// A layer that fades moves the pose while its weight changes, even with its clip at rest, as a clip does while its speed changes from a stop.
bool AnimatorComponent3D::Pool::isAnimating(std::span<const std::uint8_t> active) const {
    for (std::size_t index = 0; index < animators.size(); ++index) {
        const Animator& animator = *animators[index];
        if (active[index] == 0) {
            continue;
        }
        if (animator.player && animator.player->isMoving()) {
            return true;
        }
        if (animator.isModifying()) {
            return true;
        }
        if (animator.isHeld()) {
            continue;
        }
        if (!animator.leaving.isEmpty() || (animator.player && animator.speedRate != 0.0F && animator.player->getSpeed() != animator.speedTarget)) {
            return true;
        }

        for (const Layer& layer : animator.layers) {
            if ((layer.player && layer.player->isMoving()) || layer.settings.weight != layer.target) {
                return true;
            }
        }
        for (const std::unique_ptr<TreeLeaf>& leaf : animator.treeLeaves) {
            if (leaf->shows && leaf->player->isMoving()) {
                return true;
            }
        }
    }

    return false;
}

std::shared_ptr<const Clip3D> AnimatorComponent3D::Animator::findClip(std::string_view name) const noexcept {
    const auto found = std::ranges::find_if(clips, [name](const std::shared_ptr<const Clip3D>& held) { return held->getName() == name; });
    return found != clips.end() ? *found : nullptr;
}

void AnimatorComponent3D::Animator::leave() const noexcept {
    listeners->alive = false;
    if (modifiers) {
        modifiers->animator = nullptr;
    }
    if (blending) {
        blending->animator = nullptr;
    }
}

void AnimatorComponent3D::Animator::setClip(std::string value) {
    if (value == clip) {
        return;
    }

    std::shared_ptr<const Clip3D> named = findClip(value);
    std::optional<AskedTracks> asked = askTracks(named, {});
    if (!asked) {
        return;
    }

    clip = std::move(value);
    options.time.reset();
    play(std::move(named), std::move(asked->entering));
}

float AnimatorComponent3D::Animator::getTime() const noexcept {
    return player ? player->getTime() : options.time.value_or(0.0F);
}

void AnimatorComponent3D::Animator::setTime(float value) {
    if (player) {
        player->setTime(value);
        return;
    }
    if (!std::isfinite(value) || value < 0.0F) {
        throw std::invalid_argument("The time of an animator is a finite number of seconds from zero, while it was given " + std::to_string(value) + ".");
    }

    options.time = value;
}

float AnimatorComponent3D::Animator::getSpeed() const noexcept {
    return player ? player->getSpeed() : options.speed;
}

void AnimatorComponent3D::Animator::setSpeed(float value) {
    if (player) {
        player->setSpeed(value);
    } else if (!std::isfinite(value)) {
        throw std::invalid_argument("The speed of an animator is a finite number.");
    } else {
        options.speed = value;
    }

    speedTarget = value;
    speedRate = 0.0F;
}

animation::Loop AnimatorComponent3D::Animator::getLoop() const noexcept {
    return player ? player->getLoop() : options.loop;
}

void AnimatorComponent3D::Animator::setLoop(animation::Loop value) noexcept {
    if (player) {
        player->setLoop(value);
        return;
    }

    options.loop = value;
}

bool AnimatorComponent3D::Animator::isPaused() const noexcept {
    return player ? player->isPaused() : options.paused;
}

void AnimatorComponent3D::Animator::setPaused(bool value) noexcept {
    if (player) {
        player->setPaused(value);
        return;
    }

    options.paused = value;
}

void AnimatorComponent3D::Animator::setSkeleton(std::shared_ptr<const Skeleton3D> value) {
    for (const Layer& layer : layers) {
        checkMask(value.get(), layer.name, layer.settings);
    }
    for (const std::unique_ptr<TreeLeaf>& leaf : treeLeaves) {
        checkTreeMask(value.get(), leaf->mask);
    }
    checkRoot(value.get(), rootMotion);
    if (player) {
        checkProperties(player->getClip());
    }
    for (const LeavingClip& leaver : leaving.getClips()) {
        checkProperties(leaver.player->getClip());
    }
    if (value) {
        bindModifiers(*value);
    }

    skeleton = std::move(value);
    pose.reset();
    if (skeleton) {
        pose.emplace(skeleton);
        pose->computeModelMatrices();
    }

    makeRoot();

    if (player) {
        bind();
    }
    for (Layer& layer : layers) {
        bindLayer(layer);
    }
    for (const std::unique_ptr<TreeLeaf>& leaf : treeLeaves) {
        bindTreeLeaf(*leaf);
    }
}

void AnimatorComponent3D::Animator::addModifier(std::string_view name, std::shared_ptr<SkeletonModifier3D> modifier, float weight) {
    if (name.empty()) {
        throw std::invalid_argument(std::format("A skeleton modifier of the animator of \"{}\" needs a name.", node.getPath()));
    }
    if (!modifier) {
        throw std::invalid_argument(std::format("The skeleton modifier \"{}\" of the animator of \"{}\" needs a modifier.", name, node.getPath()));
    }
    if (!(weight >= 0.0F && weight <= 1.0F)) {
        throw std::invalid_argument(std::format("The weight of the skeleton modifier \"{}\" must be from 0 to 1, while it was given {}.", name, weight));
    }
    if (modifiers && std::ranges::find(modifiers->entries, name, &Modifier::name) != modifiers->entries.end()) {
        throw std::invalid_argument(std::format("The animator of \"{}\" holds a skeleton modifier named \"{}\" already. Give the modifier another name.", node.getPath(), name));
    }
    if (!modifier->holder.expired()) {
        throw std::invalid_argument(std::format("The skeleton modifier \"{}\" of the animator of \"{}\" is in an animator already, whose skeleton it is bound to. Make a modifier of its own for each animator, or remove it from the other one first.", name, node.getPath()));
    }

    if (skeleton) {
        modifier->bind(*skeleton);
    }
    if (!modifiers) {
        modifiers = std::make_shared<Modifiers>();
        modifiers->animator = this;
    }

    modifier->holder = modifiers;
    modifiers->entries.push_back({.name = std::string(name), .modifier = std::move(modifier), .weight = weight, .target = weight});
}

AnimatorComponent3D::Modifier& AnimatorComponent3D::Animator::getModifier(std::string_view name) const {
    if (modifiers) {
        const auto found = std::ranges::find(modifiers->entries, name, &Modifier::name);
        if (found != modifiers->entries.end()) {
            return *found;
        }
    }

    throw std::invalid_argument(std::format("The animator of \"{}\" holds no skeleton modifier named \"{}\".", node.getPath(), name));
}

void AnimatorComponent3D::Animator::fadeModifiers(float deltaSeconds) const {
    for (Modifier& entry : modifiers->entries) {
        if (entry.rate == 0.0F || entry.weight == entry.target) {
            continue;
        }

        const float step = entry.rate * deltaSeconds;
        entry.weight = entry.weight < entry.target ? std::min(entry.target, entry.weight + step) : std::max(entry.target, entry.weight - step);
    }
}

bool AnimatorComponent3D::Animator::isModifying() const noexcept {
    if (!modifiers || !pose) {
        return false;
    }

    const bool fades = std::ranges::any_of(modifiers->entries, [](const Modifier& entry) { return entry.weight != entry.target; });
    return fades || modifiers->moving;
}

// A modifier that refuses the new skeleton, whatever its error, such as the one of a plugin, keeps the skeleton as it was, so every modifier binds back to that skeleton.
void AnimatorComponent3D::Animator::bindModifiers(const Skeleton3D& bound) const {
    if (!modifiers) {
        return;
    }

    try {
        for (const Modifier& entry : modifiers->entries) {
            entry.modifier->bind(bound);
        }
    } catch (const std::exception&) {
        if (skeleton) {
            for (const Modifier& entry : modifiers->entries) {
                entry.modifier->bind(*skeleton);
            }
        }
        throw;
    }
}

// A track of a plugin is found when the clip starts, so a plugin that adds its track later reaches the clips that start after it.
std::vector<std::shared_ptr<AnimatorComponent3D::PluginTrack>> AnimatorComponent3D::Animator::findPluginTracks(const Clip3D& played) const {
    std::vector<std::shared_ptr<PluginTrack>> found;
    const std::span<const Track3D> tracks = played.getTracks();
    for (std::size_t index = 0; index < tracks.size(); ++index) {
        const Track3D& track = tracks[index];
        if (track.getType() != Track3D::Type::Weights && !partOf(track) && animation->hasTrack(track.getProperty())) {
            found.push_back(std::make_shared<PluginTrack>(PluginTrack{.offset = played.getValueOffset(index), .components = componentsOf(played, track), .target = track.getTarget(), .track = animation->findTrack(track.getProperty())}));
        }
    }

    return found;
}

// A plugin may run code of the app while it tells a rest, so the tracks wait in lists of the call, and what the call reads after an answer it holds itself until it knows that the animator lives.
std::optional<AnimatorComponent3D::AskedTracks> AnimatorComponent3D::Animator::askTracks(const std::shared_ptr<const Clip3D>& entering, std::span<const std::shared_ptr<const Clip3D>> sources) const {
    AskedTracks asked;
    if (entering) {
        checkTracks(*entering);
        checkProperties(*entering);
        asked.entering = findPluginTracks(*entering);
    }
    for (const std::shared_ptr<const Clip3D>& source : sources) {
        std::vector<std::shared_ptr<PluginTrack>>& tracks = asked.leaving.emplace_back();
        if (source) {
            checkProperties(*source);
            tracks = findPluginTracks(*source);
        }
    }

    std::vector<std::shared_ptr<PluginTrack>> unanswered = asked.entering;
    for (const std::vector<std::shared_ptr<PluginTrack>>& tracks : asked.leaving) {
        unanswered.insert(unanswered.end(), tracks.begin(), tracks.end());
    }

    const std::shared_ptr<Listeners> held = listeners;
    const std::uint64_t started = starts;
    for (const std::shared_ptr<PluginTrack>& track : unanswered) {
        // A track that left while another one answered keeps no rest, and the next update names it.
        if (track->track.lifetime.isEnded()) {
            continue;
        }

        track->rest = track->track.client.getRest(node.getTree().getKey(), node.getKey(), track->target);
        if (!held->alive || starts != started) {
            return std::nullopt;
        }
    }

    const auto holds = [this](const std::shared_ptr<const Clip3D>& asking) { return !asking || findClip(asking->getName()) == asking; };
    const bool keeps = holds(entering) && std::ranges::all_of(sources, holds);
    return keeps ? std::optional(std::move(asked)) : std::nullopt;
}

void AnimatorComponent3D::Animator::start() {
    std::shared_ptr<const Clip3D> named = findClip(clip);
    if (std::optional<AskedTracks> asked = askTracks(named, {})) {
        play(std::move(named), std::move(asked->entering));
    }
}

// The way the last clip played carries over to the next one, which starts at the time the animator was given or at its start.
void AnimatorComponent3D::Animator::play(std::shared_ptr<const Clip3D> playing, std::vector<std::shared_ptr<PluginTrack>> tracks) {
    ++starts;
    if (player) {
        options.loop = player->getLoop();
        options.speed = player->getSpeed();
        options.paused = player->isPaused();
    }

    player.reset();
    boneTracks.clear();
    nodeTracks.clear();
    leaveTracks(pluginTracks);
    weightsTracks.clear();
    propertyTracks.clear();
    visibilityTracks.clear();
    morphWeights.clear();
    dropLeaving(leaving.getClips().size());
    if (!playing) {
        return;
    }

    player = std::make_unique<ClipPlayer3D>(std::move(playing), options);
    options.time.reset();

    pluginTracks = std::move(tracks);
    connect(*player);
    bind();
}

// The clip that starts to fade out goes on in a player of its own from where it stands, on its way back too for a clip that turns at its ends. No listener hears that player, which stands still only while the animator is paused, and the way the clip before played carries over to the new clip as `play` carries it. The clips that faded out before it go on under it, unless the crossfade names the clip that it starts from.
bool AnimatorComponent3D::Animator::crossfade(std::string_view name, const Animator3D::Crossfade& with) {
    const bool named = !with.from.empty();
    const animation::FadeProgress progress{.fade = {.seconds = with.seconds, .curve = with.curve, .sync = with.sync}, .elapsed = with.elapsed};
    const bool goesOn = named && player && leaving.getClips().size() == 1 && clip == name && leaving.getClips().front().player->getClip().getName() == with.from;
    if (!goesOn) {
        const std::shared_ptr<const Clip3D> entering = findClip(name);
        std::shared_ptr<const Clip3D> source;
        if (with.seconds > 0.0F) {
            source = named ? findClip(with.from) : (player ? player->getClipPointer() : nullptr);
        }

        std::optional<AskedTracks> asked = askTracks(entering, source ? std::span(&source, 1) : std::span<const std::shared_ptr<const Clip3D>>());
        if (!asked) {
            return false;
        }

        LeavingClip last{.progress = progress};
        animation::LeavingClips<LeavingClip> before;
        if (source) {
            last.player = std::make_unique<ClipPlayer3D>(source, ClipPlayer3D::Options{.loop = getLoop(), .speed = getSpeed()});
            last.pluginTracks = std::move(asked->leaving.front());
        }
        if (source && !named) {
            last.player->restore(player->save());
            last.player->setPaused(false);
            before = std::exchange(leaving, {});
        }

        clip = entering->getName();
        options.time.reset();
        play(entering, std::move(asked->entering));
        if (last.player) {
            bindTracks(last.player->getClip(), last.boneTracks, last.nodeTracks, last.weightsTracks, last.propertyTracks);
            leaving = std::move(before);
            if (std::optional<LeavingClip> faintest = leaving.add(std::move(last))) {
                leaveTracks(faintest->pluginTracks);
            }

            matchClips();
            bindRoot();
        }
    }

    if (with.time) {
        setTime(*with.time);
    }
    if (leaving.isEmpty()) {
        return true;
    }

    LeavingClip& newest = leaving.getClips().back();
    if (with.fromTime) {
        newest.player->setTime(*with.fromTime);
    }

    newest.progress = progress;
    return true;
}

void AnimatorComponent3D::Animator::connect(ClipPlayer3D& played) {
    // clang-format off
    static_cast<void>(played.eventFired.connect([events = &passed, held = listeners, started = &played](const animation::Event& event) {
        events->push_back({.listeners = held, .clip = started->getClipPointer(), .event = &event});
    }));
    static_cast<void>(played.completed.connect([events = &passed, held = listeners, started = &played](const animation::Event& ended) {
        events->push_back({.listeners = held, .clip = started->getClipPointer(), .event = nullptr, .time = ended.time});
    }));
    // clang-format on
}

void AnimatorComponent3D::Animator::addLayer(std::string_view name, const Animator3D::Layer& settings) {
    const std::string path = node.getPath();
    if (name.empty()) {
        throw std::invalid_argument("A layer of the animator of \"" + path + "\" needs a name, which the animator finds it by.");
    }
    if (findLayer(name) != nullptr) {
        throw std::invalid_argument(std::format("The animator of \"{}\" holds a layer named \"{}\" already.", path, name));
    }
    if (!findClip(settings.clip)) {
        throw std::invalid_argument(std::format("The animator of \"{}\" holds no clip named \"{}\" for the layer \"{}\". Add the clip to the animator first.", path, settings.clip, name));
    }
    if (!(settings.weight >= 0.0F && settings.weight <= 1.0F)) {
        throw std::invalid_argument(std::format("The weight of the layer \"{}\" must be from 0 to 1, while it was given {}.", name, settings.weight));
    }
    if (!std::isfinite(settings.speed)) {
        throw std::invalid_argument(std::format("The speed of the layer \"{}\" must be a finite number.", name));
    }
    for (const auto& [bone, weight] : settings.mask) {
        if (!(weight >= 0.0F && weight <= 1.0F)) {
            throw std::invalid_argument(std::format("The weight of the bone \"{}\" in the mask of the layer \"{}\" must be from 0 to 1, while it was given {}.", bone, name, weight));
        }
    }

    checkMask(skeleton.get(), name, settings);
    layers.push_back({.name = std::string(name), .settings = settings, .target = settings.weight, .rate = 0.0F});
    startLayer(layers.back());
}

void AnimatorComponent3D::Animator::checkMask(const Skeleton3D* checked, std::string_view layer, const Animator3D::Layer& settings) const {
    if (checked == nullptr) {
        return;
    }

    for (const auto& [bone, weight] : settings.mask) {
        if (!checked->findBone(bone)) {
            throw std::invalid_argument(std::format("The skeleton of the animator of \"{}\" has no bone \"{}\", which the mask of the layer \"{}\" names.", node.getPath(), bone, layer));
        }
    }
}

void AnimatorComponent3D::Animator::checkRoot(const Skeleton3D* checked, const std::optional<Animator3D::RootMotion>& value) const {
    if (!value) {
        return;
    }
    if (value->bone.empty()) {
        throw std::invalid_argument(std::format("The root motion of the animator of \"{}\" needs the name of its root bone, such as \"hips\".", node.getPath()));
    }
    if (checked != nullptr && !checked->findBone(value->bone)) {
        throw std::invalid_argument(std::format("The skeleton of the animator of \"{}\" has no bone \"{}\", which its root motion names.", node.getPath(), value->bone));
    }
}

void AnimatorComponent3D::Animator::setRootMotion(std::optional<Animator3D::RootMotion> value) {
    checkRoot(skeleton.get(), value);
    rootMotion = std::move(value);
    rootDelta = {};
    makeRoot();
}

void AnimatorComponent3D::Animator::makeRoot() {
    root.reset();
    posed.reset();
    if (rootMotion && skeleton) {
        root.emplace(*skeleton, *skeleton->findBone(rootMotion->bone), *rootMotion);
    }

    bindRoot();
    for (Layer& layer : layers) {
        bindLayer(layer);
    }
    for (const std::unique_ptr<TreeLeaf>& leaf : treeLeaves) {
        bindTreeLeaf(*leaf);
    }
}

void AnimatorComponent3D::Animator::bindRoot() {
    if (!root) {
        return;
    }

    if (player) {
        root->bind(player->getClip(), rootClip);
    }
    for (LeavingClip& leaver : leaving.getClips()) {
        root->bind(leaver.player->getClip(), leaver.root);
    }
}

void AnimatorComponent3D::Animator::captureRoot() {
    if (player) {
        root->capture(rootClip, *player);
    }
    for (LeavingClip& leaver : leaving.getClips()) {
        root->capture(leaver.root, *leaver.player);
    }
    for (Layer& layer : layers) {
        if (layer.player) {
            root->capture(layer.root, *layer.player);
        }
    }
    for (const std::unique_ptr<TreeLeaf>& leaf : treeLeaves) {
        if (leaf->shows) {
            root->capture(leaf->root, *leaf->player);
        }
    }
}

// The motion blends as the bones do: the clips that fade out by their shares of the pose, the clips of blend trees that override by their weights among the weight of the clip under them, and each override layer that shows by its weight and the share of the root bone in its mask.
void AnimatorComponent3D::Animator::moveRoot(float deltaSeconds) {
    RootMotion3D::Step step{};
    if (player) {
        step = root->measure(rootClip, *player);
    }
    // clang-format off
    leaving.visit([&](const LeavingClip& leaver, animation::LeavingClips<LeavingClip>::Part part) {
        step = RootMotion3D::mix(step, root->measure(leaver.root, *leaver.player), part.share);
    });
    // clang-format on

    float total = 1.0F - treeWeight;
    for (const std::unique_ptr<TreeLeaf>& leaf : treeLeaves) {
        const float share = leaf->weight * leaf->rootShare;
        if (!leaf->shows || leaf->additive || !(share > 0.0F)) {
            continue;
        }

        total += share;
        step = RootMotion3D::mix(step, root->measure(leaf->root, *leaf->player), share / total);
    }
    for (const Layer& layer : layers) {
        const float share = layer.settings.weight * layer.rootShare;
        const bool shows = layer.player && share > 0.0F && (layer.settings.holding || !layer.player->isFinished());
        if (shows && layer.settings.mode == animation::LayerMode::Override) {
            step = RootMotion3D::mix(step, root->measure(layer.root, *layer.player), share);
        }
    }

    // A character mirrored along one of the two axes around its up turns the other way, as its steps do.
    const math::Vec3 scale = node.getScale();
    const math::Vec3 moved = node.getRotation().rotate(scale * step.position);
    const float turn = std::signbit(scale.x) == std::signbit(scale.z) ? step.turn : -step.turn;
    rootDelta = {.position = moved, .turn = turn, .seconds = deltaSeconds};
    if (!rootMotion->moveNode) {
        return;
    }

    node.setPosition(node.getPosition() + moved);
    node.setRotation((node.getRotation() * math::Quat::fromAxisAngle(math::Vec3::up(), turn)).getNormalized());
}

void AnimatorComponent3D::Animator::startLayer(Layer& layer) {
    layer.player.reset();
    layer.boneTracks.clear();
    std::shared_ptr<const Clip3D> layerClip = findClip(layer.settings.clip);
    if (!layerClip) {
        return;
    }

    layer.player = std::make_unique<ClipPlayer3D>(std::move(layerClip), ClipPlayer3D::Options{.loop = layer.settings.loop, .speed = layer.settings.speed});
    connect(*layer.player);
    bindLayer(layer);
}

AnimatorComponent3D::Layer* AnimatorComponent3D::Animator::findLayer(std::string_view name) noexcept {
    const auto found = std::ranges::find(layers, name, &Layer::name);
    return found != layers.end() ? &*found : nullptr;
}

AnimatorComponent3D::Layer& AnimatorComponent3D::Animator::getLayer(std::string_view name) {
    Layer* layer = findLayer(name);
    if (layer == nullptr) {
        throw std::invalid_argument(std::format("The animator of \"{}\" holds no layer named \"{}\".", node.getPath(), name));
    }

    return *layer;
}

// Only the bones that the mask gives a share take a track, so a layer of an arm costs the tracks of the arm.
void AnimatorComponent3D::Animator::bindLayer(Layer& layer) {
    posed.reset();
    layer.boneTracks.clear();
    if (!skeleton || !layer.player) {
        return;
    }

    if (root) {
        root->bind(layer.player->getClip(), layer.root);
        const auto found = layer.settings.mask.find(rootMotion->bone);
        const bool masked = !layer.settings.mask.empty();
        layer.rootShare = !masked ? 1.0F : found != layer.settings.mask.end() ? found->second : 0.0F;
    }

    const Clip3D& layerClip = layer.player->getClip();
    const std::span<const Track3D> tracks = layerClip.getTracks();
    for (std::size_t index = 0; index < tracks.size(); ++index) {
        const Track3D& track = tracks[index];
        const std::optional<Part> part = partOf(track);
        const std::optional<std::size_t> bone = part ? skeleton->findBone(track.getTarget()) : std::nullopt;
        if (!bone) {
            continue;
        }

        float share = 1.0F;
        if (!layer.settings.mask.empty()) {
            const auto found = layer.settings.mask.find(track.getTarget());
            share = found != layer.settings.mask.end() ? found->second : 0.0F;
        }
        if (share > 0.0F) {
            layer.boneTracks.push_back({.offset = layerClip.getValueOffset(index), .bone = *bone, .part = *part, .share = share});
        }
    }
}

void AnimatorComponent3D::Animator::advance(float deltaSeconds) {
    if (player) {
        advanceSpeed(deltaSeconds);
        player->update(deltaSeconds);
    }

    advanceLeaving(deltaSeconds);
    advanceTree(deltaSeconds);
    advanceLayers(deltaSeconds);
}

void AnimatorComponent3D::Animator::findPosing() noexcept {
    const bool modified = modifiers && !modifiers->entries.empty();
    if (!pose || modified) {
        posed.reset();
        posing = pose.has_value();
        return;
    }

    const std::uint64_t hash = computePoseHash();
    posing = posed != hash;
    posed = hash;
}

std::uint64_t AnimatorComponent3D::Animator::computePoseHash() const noexcept {
    core::Fnv1a<std::uint64_t> hash;
    // clang-format off
    const auto mixPlayer = [&hash](const ClipPlayer3D* played, float weight) {
        hash.mix(played != nullptr ? 1U : 0U);
        if (played != nullptr) {
            hash.mix(std::bit_cast<std::uint32_t>(played->getTime()));
            hash.mix(played->isFinished() ? 1U : 0U);
        }

        hash.mix(std::bit_cast<std::uint32_t>(weight));
    };
    // clang-format on
    hash.mix(holding ? 1U : 0U);
    mixPlayer(player.get(), leaving.getPlayingWeight());
    leaving.visit([&mixPlayer](const LeavingClip& leaver, animation::LeavingClips<LeavingClip>::Part part) { mixPlayer(leaver.player.get(), part.weight); });

    hash.mix(std::bit_cast<std::uint32_t>(treeWeight));
    for (const std::unique_ptr<TreeLeaf>& leaf : treeLeaves) {
        hash.mix(leaf->shows ? 1U : 0U);
        hash.mix(leaf->additive ? 1U : 0U);
        mixPlayer(leaf->player.get(), leaf->weight);
    }

    for (const Layer& layer : layers) {
        hash.mix(static_cast<std::uint64_t>(layer.settings.mode));
        hash.mix(layer.settings.holding ? 1U : 0U);
        mixPlayer(layer.player.get(), layer.settings.weight);
    }

    return hash.getValue();
}

bool AnimatorComponent3D::Animator::isShareable() const noexcept {
    const bool layered = std::ranges::any_of(layers, [](const Layer& layer) { return layer.player != nullptr; });
    const bool modified = modifiers && !modifiers->entries.empty();
    return player && leaving.isEmpty() && !layered && !modified && !showsTree() && (holding || !player->isFinished());
}

bool AnimatorComponent3D::Animator::isHeld() const noexcept {
    return player ? player->isPaused() : options.paused;
}

void AnimatorComponent3D::Animator::advanceSpeed(float deltaSeconds) {
    const float speed = player->getSpeed();
    if (speedRate == 0.0F || isHeld() || speed == speedTarget) {
        return;
    }

    const float step = speedRate * deltaSeconds;
    const float moved = speed < speedTarget ? std::min(speedTarget, speed + step) : std::max(speedTarget, speed - step);
    player->setSpeed(moved);
}

// A clip that follows another moves only in an update that moves the time, so a held animator holds both. The events of a layer that shows nothing of its clip are left out, while the end of the clip still counts.
void AnimatorComponent3D::Animator::advanceLayers(float deltaSeconds) {
    const float step = isHeld() ? 0.0F : deltaSeconds;
    for (Layer& layer : layers) {
        float& weight = layer.settings.weight;
        if (weight < layer.target) {
            weight = std::min(layer.target, weight + layer.rate * step);
        } else if (weight > layer.target) {
            weight = std::max(layer.target, weight - layer.rate * step);
        }
        if (!layer.player) {
            continue;
        }

        const auto before = static_cast<std::ptrdiff_t>(passed.size());
        if (layer.settings.sync && player && step > 0.0F) {
            layer.player->follow(player->getShare());
        } else {
            layer.player->update(step);
        }
        if (weight <= 0.0F) {
            passed.erase(std::remove_if(passed.begin() + before, passed.end(), [](const Pending& each) { return each.event != nullptr; }), passed.end());
        }
    }
}

// Each clip that fades out moves after the clip that follows it, whose share of a pass a fade that syncs gives it.
void AnimatorComponent3D::Animator::advanceLeaving(float deltaSeconds) {
    const float step = isHeld() ? 0.0F : deltaSeconds;
    const ClipPlayer3D* next = player.get();
    for (LeavingClip& leaver : std::views::reverse(leaving.getClips())) {
        if (leaver.progress.fade.sync && step > 0.0F) {
            leaver.player->follow(next->getShare());
        } else {
            leaver.player->update(step);
        }

        next = leaver.player.get();
    }

    if (const std::size_t gone = leaving.advance(step); gone > 0) {
        dropLeaving(gone);
        matchClips();
    }
}

void AnimatorComponent3D::Animator::dropLeaving(std::size_t count) {
    for (LeavingClip& leaver : std::span(leaving.getClips()).first(count)) {
        leaveTracks(leaver.pluginTracks);
    }

    leaving.removeOldest(count);
}

// The clips that leave the trees stay with their players, so a clip that comes back costs no allocation, and a clip that comes back plays from its start unless its leaf seeks.
void AnimatorComponent3D::Animator::blendLeaves(std::span<const animation::BlendTree::Leaf> leaves, float weight) {
    for (const std::unique_ptr<TreeLeaf>& leaf : treeLeaves) {
        leaf->showed = leaf->shows;
        leaf->shows = false;
        leaf->leader = nullptr;
    }

    for (const animation::BlendTree::Leaf& given : leaves) {
        TreeLeaf& leaf = takeTreeLeaf(given.key, given.clip, given.mask);
        ClipPlayer3D& played = *leaf.player;
        leaf.shows = true;
        leaf.weight = given.weight;
        leaf.additive = given.additive;
        leaf.group = given.group;
        if (played.getSpeed() != given.speed) {
            played.setSpeed(given.speed);
        }
        if (played.getLoop() != given.loop) {
            played.setLoop(given.loop);
        }
        if (given.seek) {
            played.setTime(*given.seek);
        } else if (!leaf.showed) {
            played.setTime(animation::Playhead::getStart(played.getClip().getDuration(), given.speed));
        }
    }

    linkLeaders();
    treeWeight = weight;
    if (weight >= 1.0F && player) {
        setClip({});
    }
}

bool AnimatorComponent3D::Animator::showsTree() const noexcept {
    return std::ranges::any_of(treeLeaves, [](const std::unique_ptr<TreeLeaf>& leaf) { return leaf->shows; });
}

// Another graph, or the same one read again, may play another clip under the key.
AnimatorComponent3D::TreeLeaf& AnimatorComponent3D::Animator::takeTreeLeaf(std::uint64_t key, std::string_view name, const animation::BlendTree::Mask* mask) {
    const auto found = std::ranges::find(treeLeaves, key, [](const std::unique_ptr<TreeLeaf>& leaf) { return leaf->key; });
    if (found == treeLeaves.end()) {
        return addTreeLeaf(key, name, mask);
    }

    TreeLeaf& leaf = **found;
    const bool sameMask = mask != nullptr ? leaf.mask == *mask : leaf.mask.empty();
    if (sameMask && leaf.player->getClip().getName() == name) {
        return leaf;
    }

    treeLeaves.erase(found);
    return addTreeLeaf(key, name, mask);
}

AnimatorComponent3D::TreeLeaf& AnimatorComponent3D::Animator::addTreeLeaf(std::uint64_t key, std::string_view name, const animation::BlendTree::Mask* mask) {
    std::shared_ptr<const Clip3D> played = findClip(name);
    if (!played) {
        throw std::invalid_argument(std::format("The animator of \"{}\" holds no clip named \"{}\", which its blend tree plays. Add the clip to the animator first.", node.getPath(), name));
    }
    if (mask != nullptr) {
        checkTreeMask(skeleton.get(), *mask);
    }

    auto leaf = std::make_unique<TreeLeaf>();
    leaf->key = key;
    leaf->mask = mask != nullptr ? *mask : animation::BlendTree::Mask{};
    leaf->player = std::make_unique<ClipPlayer3D>(std::move(played), ClipPlayer3D::Options{});
    TreeLeaf* listened = leaf.get();
    // clang-format off
    static_cast<void>(leaf->player->eventFired.connect([events = &passed, held = listeners, listened](const animation::Event& event) {
        if (listened->reports) {
            events->push_back({.listeners = held, .clip = listened->player->getClipPointer(), .event = &event});
        }
    }));
    static_cast<void>(leaf->player->completed.connect([events = &passed, held = listeners, listened](const animation::Event& ended) {
        if (listened->reports) {
            events->push_back({.listeners = held, .clip = listened->player->getClipPointer(), .event = nullptr, .time = ended.time});
        }
    }));
    // clang-format on
    bindTreeLeaf(*leaf);
    treeLeaves.push_back(std::move(leaf));
    return *treeLeaves.back();
}

void AnimatorComponent3D::Animator::dropTreeLeaves(const Clip3D& played) {
    if (std::erase_if(treeLeaves, [&played](const std::unique_ptr<TreeLeaf>& leaf) { return &leaf->player->getClip() == &played; }) > 0) {
        linkLeaders();
    }
}

// The heaviest clip of a group leads it, the first of the clips of one weight among them.
void AnimatorComponent3D::Animator::linkLeaders() {
    for (const std::unique_ptr<TreeLeaf>& leaf : treeLeaves) {
        leaf->leader = nullptr;
        if (!leaf->shows || !leaf->group) {
            continue;
        }

        const TreeLeaf* heaviest = nullptr;
        for (const std::unique_ptr<TreeLeaf>& other : treeLeaves) {
            if (other->shows && other->group == leaf->group && (heaviest == nullptr || other->weight > heaviest->weight)) {
                heaviest = other.get();
            }
        }

        leaf->leader = heaviest == leaf.get() ? nullptr : heaviest;
    }

    for (const std::unique_ptr<TreeLeaf>& leaf : treeLeaves) {
        leaf->reports = leaf->shows && leaf->leader == nullptr;
    }
}

void AnimatorComponent3D::Animator::checkTreeMask(const Skeleton3D* checked, const animation::BlendTree::Mask& mask) const {
    if (checked == nullptr) {
        return;
    }

    for (const auto& [bone, weight] : mask) {
        if (!checked->findBone(bone)) {
            throw std::invalid_argument(std::format("The skeleton of the animator of \"{}\" has no bone \"{}\", which a mask of its blend tree names.", node.getPath(), bone));
        }
    }
}

// Only the bones that the mask gives a share take a track, as for a layer.
void AnimatorComponent3D::Animator::bindTreeLeaf(TreeLeaf& leaf) {
    posed.reset();
    leaf.boneTracks.clear();
    if (!skeleton) {
        return;
    }

    if (root) {
        root->bind(leaf.player->getClip(), leaf.root);
        const auto found = leaf.mask.find(rootMotion->bone);
        leaf.rootShare = leaf.mask.empty() ? 1.0F : found != leaf.mask.end() ? found->second : 0.0F;
    }

    const Clip3D& leafClip = leaf.player->getClip();
    const std::span<const Track3D> tracks = leafClip.getTracks();
    for (std::size_t index = 0; index < tracks.size(); ++index) {
        const Track3D& track = tracks[index];
        const std::optional<Part> part = partOf(track);
        const std::optional<std::size_t> bone = part ? skeleton->findBone(track.getTarget()) : std::nullopt;
        if (!bone) {
            continue;
        }

        const auto found = leaf.mask.find(track.getTarget());
        const float share = leaf.mask.empty() ? 1.0F : found != leaf.mask.end() ? found->second : 0.0F;
        if (share > 0.0F) {
            leaf.boneTracks.push_back({.offset = leafClip.getValueOffset(index), .bone = *bone, .part = *part, .share = share});
        }
    }
}

// The clips that lead move by the time first, so the clips that follow them take the share of a pass that their leaders reached in this update. A held animator holds them all, whose root bones then move nothing.
void AnimatorComponent3D::Animator::advanceTree(float deltaSeconds) {
    const float step = isHeld() ? 0.0F : deltaSeconds;
    for (const std::unique_ptr<TreeLeaf>& leaf : treeLeaves) {
        if (leaf->shows && leaf->leader == nullptr) {
            leaf->player->update(step);
        }
    }
    for (const std::unique_ptr<TreeLeaf>& leaf : treeLeaves) {
        if (!leaf->shows || leaf->leader == nullptr) {
            continue;
        }

        if (step > 0.0F) {
            leaf->player->follow(leaf->leader->player->getShare());
        } else {
            leaf->player->update(0.0F);
        }
    }
}

// The start of the clip of the state ends the crossfade that went on, so its clips that fade out start again too.
bool AnimatorComponent3D::Animator::restartsLeaving(const Animator3D::State& state, bool restarts) const noexcept {
    const auto same = [](const LeavingClip& leaver, const Animator3D::State::Leaving& saved) { return leaver.player->getClip().getName() == saved.clip; };
    return state.player && !state.leaving.empty() && (restarts || !std::ranges::equal(leaving.getClips(), state.leaving, same));
}

// A crossfade of the state plays its clips that fade out again by name, and players of the same clips go on playing, so a restore of the same crossfade allocates nothing.
void AnimatorComponent3D::Animator::restoreLeaving(const Animator3D::State& state, std::vector<std::vector<std::shared_ptr<PluginTrack>>> tracks) {
    std::vector<LeavingClip>& leavers = leaving.getClips();
    if (!state.player || state.leaving.empty()) {
        dropLeaving(leavers.size());
        matchClips();
        return;
    }

    if (restartsLeaving(state, false)) {
        dropLeaving(leavers.size());
        for (std::size_t index = 0; index < state.leaving.size(); ++index) {
            LeavingClip& leaver = leavers.emplace_back();
            leaver.player = std::make_unique<ClipPlayer3D>(findClip(state.leaving[index].clip), ClipPlayer3D::Options{});
            leaver.pluginTracks = std::move(tracks[index]);
            bindTracks(leaver.player->getClip(), leaver.boneTracks, leaver.nodeTracks, leaver.weightsTracks, leaver.propertyTracks);
        }

        matchClips();
        bindRoot();
    }

    for (std::size_t index = 0; index < leavers.size(); ++index) {
        leavers[index].player->restore(state.leaving[index].player);
        leavers[index].progress = state.leaving[index].progress;
    }
}

// A clip of a tree that the animator holds under the same key goes on with its player, so a restore of the same blend allocates nothing. The clips take the order of the state, since the order in which the weights add up shows in the last bits of the pose, and the clips that came after the state leave.
void AnimatorComponent3D::Animator::restoreTree(const Animator3D::State& state) {
    for (std::size_t index = 0; index < state.leaves.size(); ++index) {
        const Animator3D::State::Leaf& saved = state.leaves[index];
        TreeLeaf& leaf = takeTreeLeaf(saved.key, saved.clip, saved.mask.empty() ? nullptr : &saved.mask);
        leaf.weight = saved.weight;
        leaf.additive = saved.additive;
        leaf.shows = saved.shows;
        leaf.showed = saved.shows;
        leaf.group = saved.group;
        leaf.player->restore(saved.player);
        std::swap(treeLeaves[index], *std::ranges::find(treeLeaves, saved.key, [](const std::unique_ptr<TreeLeaf>& held) { return held->key; }));
    }

    treeLeaves.resize(state.leaves.size());
    linkLeaders();
    treeWeight = state.treeWeight;
}

void AnimatorComponent3D::Animator::bind() {
    bindTracks(player->getClip(), boneTracks, nodeTracks, weightsTracks, propertyTracks);
    bindVisibility(player->getClip());
    for (LeavingClip& leaver : leaving.getClips()) {
        bindTracks(leaver.player->getClip(), leaver.boneTracks, leaver.nodeTracks, leaver.weightsTracks, leaver.propertyTracks);
    }

    matchClips();
    bindRoot();
}

void AnimatorComponent3D::Animator::bindVisibility(const Clip3D& played) {
    visibilityTracks.clear();
    const std::span<const Track3D> tracks = played.getTracks();
    for (std::size_t index = 0; index < tracks.size(); ++index) {
        if (tracks[index].getType() != Track3D::Type::Boolean || tracks[index].getProperty() != "visible") {
            continue;
        }

        nodes3d::Node3D target = findNode(node, tracks[index].getTarget());
        if (target.isValid()) {
            visibilityTracks.push_back({.offset = played.getValueOffset(index), .node = std::move(target)});
        }
    }
}

void AnimatorComponent3D::Animator::bindTracks(const Clip3D& played, std::vector<BoneTrack>& bones, std::vector<NodeTrack>& nodes, std::vector<WeightsTrack>& weights, std::vector<PropertyTrack>& properties) const {
    bones.clear();
    nodes.clear();
    weights.clear();
    properties.clear();
    const std::span<const Track3D> tracks = played.getTracks();
    for (std::size_t index = 0; index < tracks.size(); ++index) {
        const Track3D& track = tracks[index];
        const std::size_t offset = played.getValueOffset(index);
        if (track.getType() == Track3D::Type::Weights) {
            nodes3d::Node3D target = findNode(node, track.getTarget());
            if (target.isValid()) {
                weights.push_back({.offset = offset, .count = track.getComponentCount(), .node = std::move(target)});
            }
            continue;
        }

        const std::optional<Part> part = partOf(track);
        if (!part) {
            std::optional<PropertyTrack> bound = animation->hasTrack(track.getProperty()) ? std::nullopt : bindProperty(played, track, offset);
            if (bound) {
                properties.push_back(std::move(*bound));
            }
            continue;
        }

        if (skeleton) {
            if (const std::optional<std::size_t> bone = skeleton->findBone(track.getTarget())) {
                bones.push_back({.offset = offset, .bone = *bone, .part = *part});
                continue;
            }
        }

        nodes3d::Node3D target = findNode(node, track.getTarget());
        if (target.isValid()) {
            nodes.push_back({.offset = offset, .node = std::move(target), .part = *part});
        }
    }

    // clang-format off
    std::ranges::stable_sort(properties, {}, [](const PropertyTrack& track) {
        return std::pair(track.component.getNode().getKey(), track.component.getType()->getName());
    });
    // clang-format on
}

// The component is found among the components of the node by the name of its type, so a node that takes the component later reaches the clips that start after it.
std::optional<AnimatorComponent3D::PropertyTrack> AnimatorComponent3D::Animator::bindProperty(const Clip3D& played, const Track3D& track, std::size_t offset) const {
    const std::string& path = track.getProperty();
    const std::size_t dot = path.find('.');
    if (dot == std::string::npos) {
        return std::nullopt;
    }

    const nodes3d::Node3D target = findNode(node, track.getTarget());
    if (!target.isValid()) {
        return std::nullopt;
    }

    const std::string_view componentName = std::string_view(path).substr(0, dot);
    const std::string_view propertyName = std::string_view(path).substr(dot + 1);
    for (const std::shared_ptr<const nodes::ComponentType>& type : target.getTree().getComponents().getTypes(target)) {
        if (type->getName() != componentName) {
            continue;
        }

        const core::TypeDescriptor::Property* property = type->getValues().findProperty(propertyName);
        if (property == nullptr) {
            throw std::invalid_argument(std::format("The clip \"{}\" keys the property \"{}\" of the \"{}\" component of \"{}\", which the component lacks.", played.getName(), propertyName, componentName, track.getTarget()));
        }

        // The keys of booleans and strings change only by steps, so they write any property that takes them, while the values between the keys of the other types need one that animates.
        const bool steps = track.getType() == Track3D::Type::Boolean || track.getType() == Track3D::Type::String;
        const bool keyable = steps ? !property->isReadOnly() : property->getFlags().animate;
        if (!keyable || !writes(track.getType(), property->getKind())) {
            throw std::invalid_argument(std::format("The clip \"{}\" keys the property \"{}\" of the \"{}\" component of \"{}\" with keys of the type \"{}\", which that property does not take. A track keys a property that tweens animate with keys of its kind, or a property that holds a boolean or a text with a track of booleans or strings.", played.getName(), propertyName, componentName, track.getTarget(), core::EnumNames<Track3D::Type>::name(track.getType())));
        }

        return PropertyTrack{.offset = offset, .type = track.getType(), .component = nodes::Component(target, type), .property = property, .limited = track.isLimited(), .strings = track.getStrings()};
    }

    return std::nullopt;
}

bool AnimatorComponent3D::Animator::writes(Track3D::Type type, core::Variant::Kind kind) noexcept {
    switch (type) {
    case Track3D::Type::Number:
        return kind == core::Variant::Kind::Number || kind == core::Variant::Kind::Integer;
    case Track3D::Type::Vec2:
        return kind == core::Variant::Kind::Vec2;
    case Track3D::Type::Vec3:
        return kind == core::Variant::Kind::Vec3;
    case Track3D::Type::Vec4:
        return kind == core::Variant::Kind::Vec4;
    case Track3D::Type::Quat:
        return kind == core::Variant::Kind::Quat;
    case Track3D::Type::Color:
        return kind == core::Variant::Kind::Color;
    case Track3D::Type::Boolean:
        return kind == core::Variant::Kind::Boolean;
    case Track3D::Type::String:
        return kind == core::Variant::Kind::String;
    case Track3D::Type::Weights:
        break;
    }

    return false;
}

std::size_t AnimatorComponent3D::Animator::componentsOf(const Clip3D& played, const Track3D& track) {
    switch (track.getType()) {
    case Track3D::Type::Number:
        return 1;
    case Track3D::Type::Vec2:
        return 2;
    case Track3D::Type::Vec3:
        return 3;
    case Track3D::Type::Vec4:
    case Track3D::Type::Quat:
    case Track3D::Type::Color:
        return 4;
    case Track3D::Type::Weights:
    case Track3D::Type::Boolean:
    case Track3D::Type::String:
        break;
    }

    throw std::invalid_argument(std::format("The track of \"{}\" in the clip \"{}\" keys the animation track \"{}\" with keys of the type \"{}\", while a track of a plugin takes one to four numbers.", track.getTarget(), played.getName(), track.getProperty(), core::EnumNames<Track3D::Type>::name(track.getType())));
}

void AnimatorComponent3D::Animator::checkTracks(const Clip3D& played) const {
    for (const Track3D& track : played.getTracks()) {
        if (!partOf(track) && animation->hasTrack(track.getProperty())) {
            static_cast<void>(componentsOf(played, track));
        }
    }
}

void AnimatorComponent3D::Animator::checkProperties(const Clip3D& played) const {
    for (const Track3D& track : played.getTracks()) {
        if (track.getType() != Track3D::Type::Weights && !partOf(track) && !animation->hasTrack(track.getProperty())) {
            static_cast<void>(bindProperty(played, track, 0));
        }
    }
}

void AnimatorComponent3D::Animator::matchClips() {
    posed.reset();
    matchPluginTracks();
    matchBones();
    gatherWeights();
}

// The clips take their tracks of the newest first, so every track of an older clip learns whether a newer one keys its target too.
void AnimatorComponent3D::Animator::matchPluginTracks() {
    const std::vector<LeavingClip>& leavers = leaving.getClips();
    for (const LeavingClip& leaver : leavers) {
        for (const std::shared_ptr<PluginTrack>& track : leaver.pluginTracks) {
            track->covered = false;
        }
    }

    for (const std::shared_ptr<PluginTrack>& track : pluginTracks) {
        matchPluginTrack(*track, leavers.size());
    }
    for (std::size_t index = leavers.size(); index-- > 0;) {
        for (const std::shared_ptr<PluginTrack>& track : leavers[index].pluginTracks) {
            matchPluginTrack(*track, index);
        }
    }
}

void AnimatorComponent3D::Animator::matchPluginTrack(PluginTrack& track, std::size_t older) const {
    const std::vector<LeavingClip>& leavers = leaving.getClips();
    track.matches.assign(leavers.size(), std::nullopt);
    for (std::size_t index = 0; index < leavers.size(); ++index) {
        const std::vector<std::shared_ptr<PluginTrack>>& others = leavers[index].pluginTracks;
        const auto found = std::ranges::find_if(others, [&track](const std::shared_ptr<PluginTrack>& other) { return other->track.name == track.track.name && other->target == track.target; });
        if (found == others.end()) {
            continue;
        }

        track.matches[index] = static_cast<std::size_t>(found - others.begin());
        (*found)->covered = (*found)->covered || index < older;
    }
}

void AnimatorComponent3D::Animator::matchBones() {
    if (!skeleton || leaving.isEmpty()) {
        return;
    }

    // The parts of the bones that the clips after the one at hand key, and those that it keys itself.
    constexpr std::size_t kParts = 3;
    const auto place = [](const BoneTrack& track) { return track.bone * kParts + static_cast<std::size_t>(track.part); };
    std::vector<bool> keyed(skeleton->getBones().size() * kParts);
    std::vector<bool> own(keyed.size());
    for (const BoneTrack& track : boneTracks) {
        keyed[place(track)] = true;
    }

    for (LeavingClip& leaver : std::views::reverse(leaving.getClips())) {
        own.assign(keyed.size(), false);
        for (const BoneTrack& track : leaver.boneTracks) {
            own[place(track)] = true;
        }

        leaver.restTracks.clear();
        for (std::size_t index = 0; index < keyed.size(); ++index) {
            if (keyed[index] && !own[index]) {
                leaver.restTracks.push_back({.bone = index / kParts, .part = static_cast<Part>(index % kParts)});
            }

            keyed[index] = keyed[index] || own[index];
        }
    }
}

// A node keeps its place while several clips key it, so each of them adds its part to the weights there.
void AnimatorComponent3D::Animator::gatherWeights() {
    morphWeights.clear();
    // clang-format off
    const auto gather = [this](std::vector<WeightsTrack>& tracks) {
        for (WeightsTrack& track : tracks) {
            const auto found = std::ranges::find(morphWeights, track.node, &MorphWeights::node);
            track.slot = static_cast<std::size_t>(found - morphWeights.begin());
            if (found == morphWeights.end()) {
                morphWeights.push_back({.node = track.node, .weights = std::vector<float>(track.count, 0.0F)});
            } else if (found->weights.size() < track.count) {
                found->weights.resize(track.count, 0.0F);
            }
        }
    };
    // clang-format on
    gather(weightsTracks);
    for (LeavingClip& leaver : leaving.getClips()) {
        gather(leaver.weightsTracks);
    }
}

const AnimatorComponent3D::MorphWeights* AnimatorComponent3D::Animator::findMorphWeights(const nodes3d::Node3D& target) const noexcept {
    const auto found = std::ranges::find(morphWeights, target, &MorphWeights::node);
    return found != morphWeights.end() ? &*found : nullptr;
}

void AnimatorComponent3D::Animator::setBlend(std::optional<Animator3D::Blend> value) {
    if (!value) {
        if (blending) {
            blending->animator = nullptr;
        }

        blending.reset();
        blend.reset();
        return;
    }

    const std::string path = node.getPath();
    if (value->layers.empty()) {
        throw std::invalid_argument(std::format("The blend of the animator of \"{}\" needs at least one layer for the blend node \"{}\".", path, value->node));
    }

    for (const std::string& layer : value->layers) {
        if (findLayer(layer) == nullptr) {
            throw std::invalid_argument(std::format("The blend of the animator of \"{}\" names the layer \"{}\", which the animator lacks. Add the layer first.", path, layer));
        }
        if (std::ranges::count(value->layers, layer) > 1) {
            throw std::invalid_argument(std::format("The blend of the animator of \"{}\" names the layer \"{}\" twice.", path, layer));
        }
    }

    animation::AnimationPlugin::BlendNode found = animation->findBlendNode(value->node);
    auto made = std::make_shared<Blending>();
    made->animator = this;
    made->node = std::move(found);
    made->weights.assign(value->layers.size(), 0.0F);
    made->view = varn::dataview::DataView::wrap(made->weights.data(), made->weights.size() * sizeof(float), {});
    if (blending) {
        blending->animator = nullptr;
    }

    blending = std::move(made);
    blend = std::move(value);
}

// The value of each target is the sum of the values of the clips that show by their parts of the pose, where a clip that leaves the target unkeyed stands at its rest, as a bone does at its bind pose. The newest clip that keys a target hands its track the sum.
void AnimatorComponent3D::Animator::queueTracks(Queue& waiting) const {
    const std::span<const float> sampled = player->getValues();
    if (leaving.isEmpty()) {
        for (const std::shared_ptr<PluginTrack>& track : pluginTracks) {
            queueTrack(waiting, track, valueOf(*track, sampled));
        }

        return;
    }

    const std::vector<LeavingClip>& leavers = leaving.getClips();
    std::array<float, animation::LeavingClips<LeavingClip>::kMaxCount> weights{};
    std::size_t next = leavers.size();
    // clang-format off
    leaving.visit([&](const LeavingClip&, animation::LeavingClips<LeavingClip>::Part part) {
        weights[--next] = part.weight;
    });
    const auto sum = [&](const PluginTrack& track, math::Vec4 value) {
        for (std::size_t index = 0; index < leavers.size(); ++index) {
            if (track.matches[index]) {
                const PluginTrack& match = *leavers[index].pluginTracks[*track.matches[index]];
                value += (valueOf(match, leavers[index].player->getValues()) - track.rest) * weights[index];
            }
        }
        return value;
    };
    // clang-format on
    for (const std::shared_ptr<PluginTrack>& track : pluginTracks) {
        const math::Vec4 playing = track->rest + (valueOf(*track, sampled) - track->rest) * leaving.getPlayingWeight();
        queueTrack(waiting, track, sum(*track, playing));
    }

    for (const LeavingClip& leaver : leavers) {
        for (const std::shared_ptr<PluginTrack>& track : leaver.pluginTracks) {
            if (!track->covered) {
                queueTrack(waiting, track, sum(*track, track->rest));
            }
        }
    }
}

void AnimatorComponent3D::Animator::queueTrack(Queue& waiting, const std::shared_ptr<PluginTrack>& track, math::Vec4 value) const {
    if (track->track.lifetime.isEnded()) {
        throw std::logic_error(std::format("The animation track \"{}\" left its registry while the animator of \"{}\" still played it. Remove a track once the animators that play it ended.", track->track.name, node.getPath()));
    }

    waiting.trackValues.push_back({.listeners = listeners, .node = node, .track = track, .value = value});
}

void AnimatorComponent3D::Animator::queueRests(Queue& waiting) {
    for (std::shared_ptr<PluginTrack>& resting : restingPluginTracks) {
        // clang-format off
        const auto keys = [&resting](const std::shared_ptr<PluginTrack>& track) {
            return track->track.name == resting->track.name && track->target == resting->target;
        };
        // clang-format on
        const bool leaves = std::ranges::any_of(leaving.getClips(), [&keys](const LeavingClip& leaver) { return std::ranges::any_of(leaver.pluginTracks, keys); });
        const bool keyed = leaves || std::ranges::any_of(pluginTracks, keys);
        if (!keyed) {
            const math::Vec4 rest = resting->rest;
            waiting.trackValues.push_back({.listeners = listeners, .node = node, .track = std::move(resting), .value = rest});
        }
    }

    restingPluginTracks.clear();
}

void AnimatorComponent3D::Animator::leaveTracks(std::vector<std::shared_ptr<PluginTrack>>& tracks) {
    std::ranges::move(tracks, std::back_inserter(restingPluginTracks));
    tracks.clear();
}

math::Vec4 AnimatorComponent3D::Animator::valueOf(const PluginTrack& track, std::span<const float> sampled) noexcept {
    std::array<float, 4> numbers{};
    std::copy_n(sampled.begin() + static_cast<std::ptrdiff_t>(track.offset), track.components, numbers.begin());
    return {numbers[0], numbers[1], numbers[2], numbers[3]};
}

std::optional<AnimatorComponent3D::Part> AnimatorComponent3D::Animator::partOf(const Track3D& track) noexcept {
    const std::string& property = track.getProperty();
    if (property == "position" && track.getType() == Track3D::Type::Vec3) {
        return Part::Position;
    }
    if (property == "rotation" && track.getType() == Track3D::Type::Quat) {
        return Part::Rotation;
    }
    if (property == "scale" && track.getType() == Track3D::Type::Vec3) {
        return Part::Scale;
    }

    return std::nullopt;
}

// The bones start each update from their rest pose, so a bone that no clip moves stands at its rest and an additive layer adds to it once, and a clip that played once to its end without holding its last pose leaves them there.
void AnimatorComponent3D::Animator::writeBones() {
    pose->setRest();
    if (player && (holding || !player->isFinished())) {
        writeClip();
        writeLeaving();
    }

    writeTree();
    writeLayers();
    if (root) {
        root->pin(pose->getLocalTransforms()[root->getBone()]);
    }
    pose->computeModelMatrices();
}

void AnimatorComponent3D::Animator::writeClip() {
    const std::span<const float> sampled = player->getValues();
    const std::span<math::Transform3D> local = pose->getLocalTransforms();
    for (const BoneTrack& track : boneTracks) {
        const float* value = sampled.data() + track.offset;
        math::Transform3D& bone = local[track.bone];
        switch (track.part) {
        case Part::Position:
            bone.position = {value[0], value[1], value[2]};
            break;
        case Part::Rotation:
            bone.rotation = math::Quat{.x = value[0], .y = value[1], .z = value[2], .w = value[3]}.getNormalized();
            break;
        case Part::Scale:
            bone.scale = {value[0], value[1], value[2]};
            break;
        }
    }
}

// Each clip that fades out, the newest first, moves the bones from the blend of the clips after it toward its own values by its share of the pose, as an override layer does, and those that it leaves unkeyed toward their rest.
void AnimatorComponent3D::Animator::writeLeaving() {
    const std::span<math::Transform3D> local = pose->getLocalTransforms();
    // clang-format off
    leaving.visit([&](const LeavingClip& leaver, animation::LeavingClips<LeavingClip>::Part part) {
        const std::span<const float> sampled = leaver.player->getValues();
        for (const BoneTrack& track : leaver.boneTracks) {
            const float* value = sampled.data() + track.offset;
            math::Transform3D& bone = local[track.bone];
            switch (track.part) {
            case Part::Position:
                bone.position = PoseBlend3D::overrideVector(bone.position, {value[0], value[1], value[2]}, part.share);
                break;
            case Part::Rotation:
                bone.rotation = PoseBlend3D::overrideRotation(bone.rotation, {.x = value[0], .y = value[1], .z = value[2], .w = value[3]}, part.share);
                break;
            case Part::Scale:
                bone.scale = PoseBlend3D::overrideVector(bone.scale, {value[0], value[1], value[2]}, part.share);
                break;
            }
        }

        for (const BoneTrack& track : leaver.restTracks) {
            const math::Transform3D& rest = skeleton->getBones()[track.bone].rest;
            math::Transform3D& bone = local[track.bone];
            switch (track.part) {
            case Part::Position:
                bone.position = PoseBlend3D::overrideVector(bone.position, rest.position, part.share);
                break;
            case Part::Rotation:
                bone.rotation = PoseBlend3D::overrideRotation(bone.rotation, rest.rotation, part.share);
                break;
            case Part::Scale:
                bone.scale = PoseBlend3D::overrideVector(bone.scale, rest.scale, part.share);
                break;
            }
        }
    });
    // clang-format on
}

// The clips of the trees that override take each part of a bone by their weights among the weight that the part gathered so far, which starts at the share of the clip under the trees, so the parts blend by weights that sum to one and a part that a mask leaves out keeps the clip under the trees. The clips that add go over them by their weights. A clip without weight moves nothing, since a part that no other clip moved has no weight to share.
void AnimatorComponent3D::Animator::writeTree() {
    if (!(treeWeight > 0.0F)) {
        return;
    }

    const std::span<math::Transform3D> local = pose->getLocalTransforms();
    treeTotals.assign(local.size() * 3, 1.0F - treeWeight);
    for (const bool additive : {false, true}) {
        for (const std::unique_ptr<TreeLeaf>& leaf : treeLeaves) {
            if (!leaf->shows || leaf->additive != additive || !(leaf->weight > 0.0F)) {
                continue;
            }

            const std::span<const float> sampled = leaf->player->getValues();
            for (const BoneTrack& track : leaf->boneTracks) {
                const float weight = leaf->weight * track.share;
                float& total = treeTotals[(track.bone * 3) + static_cast<std::size_t>(track.part)];
                total += additive ? 0.0F : weight;
                const float share = additive ? weight : weight / total;
                const float* value = sampled.data() + track.offset;
                math::Transform3D& bone = local[track.bone];
                switch (track.part) {
                case Part::Position: {
                    const math::Vec3 position{value[0], value[1], value[2]};
                    bone.position = additive ? PoseBlend3D::addPosition(bone.position, position, share) : PoseBlend3D::overrideVector(bone.position, position, share);
                    break;
                }
                case Part::Rotation: {
                    const math::Quat rotation{.x = value[0], .y = value[1], .z = value[2], .w = value[3]};
                    bone.rotation = additive ? PoseBlend3D::addRotation(bone.rotation, rotation, share) : PoseBlend3D::overrideRotation(bone.rotation, rotation, share);
                    break;
                }
                case Part::Scale: {
                    const math::Vec3 scale{value[0], value[1], value[2]};
                    bone.scale = additive ? PoseBlend3D::addScale(bone.scale, scale, share) : PoseBlend3D::overrideVector(bone.scale, scale, share);
                    break;
                }
                }
            }
        }
    }
}

void AnimatorComponent3D::Animator::writeLayers() {
    const std::span<math::Transform3D> local = pose->getLocalTransforms();
    for (const Layer& layer : layers) {
        if (!layer.player || layer.settings.weight <= 0.0F || (!layer.settings.holding && layer.player->isFinished())) {
            continue;
        }

        const bool additive = layer.settings.mode == animation::LayerMode::Additive;
        const std::span<const float> sampled = layer.player->getValues();
        for (const BoneTrack& track : layer.boneTracks) {
            const float share = layer.settings.weight * track.share;
            const float* value = sampled.data() + track.offset;
            math::Transform3D& bone = local[track.bone];
            switch (track.part) {
            case Part::Position: {
                const math::Vec3 position{value[0], value[1], value[2]};
                bone.position = additive ? PoseBlend3D::addPosition(bone.position, position, share) : PoseBlend3D::overrideVector(bone.position, position, share);
                break;
            }
            case Part::Rotation: {
                const math::Quat rotation{.x = value[0], .y = value[1], .z = value[2], .w = value[3]};
                bone.rotation = additive ? PoseBlend3D::addRotation(bone.rotation, rotation, share) : PoseBlend3D::overrideRotation(bone.rotation, rotation, share);
                break;
            }
            case Part::Scale: {
                const math::Vec3 scale{value[0], value[1], value[2]};
                bone.scale = additive ? PoseBlend3D::addScale(bone.scale, scale, share) : PoseBlend3D::overrideVector(bone.scale, scale, share);
                break;
            }
            }
        }
    }
}

void AnimatorComponent3D::Animator::writeNodes() const {
    const std::span<const float> sampled = player->getValues();
    for (const NodeTrack& track : nodeTracks) {
        if (!track.node.isValid()) {
            continue;
        }

        nodes3d::Node3D moved = track.node;
        const float* value = sampled.data() + track.offset;
        switch (track.part) {
        case Part::Position:
            moved.setPosition({value[0], value[1], value[2]});
            break;
        case Part::Rotation:
            moved.setRotation({.x = value[0], .y = value[1], .z = value[2], .w = value[3]});
            break;
        case Part::Scale:
            moved.setScale({value[0], value[1], value[2]});
            break;
        }
    }

    for (const VisibilityTrack& track : visibilityTracks) {
        const bool visible = sampled[track.offset] >= 0.5F;
        if (track.node.isValid() && track.node.isVisible() != visible) {
            nodes3d::Node3D shown = track.node;
            shown.setVisible(visible);
        }
    }

    // clang-format off
    leaving.visit([](const LeavingClip& leaver, animation::LeavingClips<LeavingClip>::Part part) {
        for (const NodeTrack& track : leaver.nodeTracks) {
            moveNode(track, leaver.player->getValues(), part.share);
        }
    });
    // clang-format on
}

void AnimatorComponent3D::Animator::moveNode(const NodeTrack& track, std::span<const float> sampled, float share) {
    if (!track.node.isValid()) {
        return;
    }

    nodes3d::Node3D moved = track.node;
    const float* value = sampled.data() + track.offset;
    switch (track.part) {
    case Part::Position:
        moved.setPosition(PoseBlend3D::overrideVector(moved.getPosition(), {value[0], value[1], value[2]}, share));
        break;
    case Part::Rotation:
        moved.setRotation(PoseBlend3D::overrideRotation(moved.getRotation(), {.x = value[0], .y = value[1], .z = value[2], .w = value[3]}, share));
        break;
    case Part::Scale:
        moved.setScale(PoseBlend3D::overrideVector(moved.getScale(), {value[0], value[1], value[2]}, share));
        break;
    }
}

// The weights of each node are the sum of those of the clips that show by their parts of the pose, where a clip that keys none for the node counts as zero.
void AnimatorComponent3D::Animator::writeWeights() {
    for (MorphWeights& entry : morphWeights) {
        std::ranges::fill(entry.weights, 0.0F);
    }

    addWeights(weightsTracks, player->getValues(), leaving.getPlayingWeight());
    // clang-format off
    leaving.visit([this](const LeavingClip& leaver, animation::LeavingClips<LeavingClip>::Part part) {
        addWeights(leaver.weightsTracks, leaver.player->getValues(), part.weight);
    });
    // clang-format on
}

void AnimatorComponent3D::Animator::addWeights(std::span<const WeightsTrack> tracks, std::span<const float> sampled, float weight) {
    for (const WeightsTrack& track : tracks) {
        std::vector<float>& weights = morphWeights[track.slot].weights;
        for (std::size_t target = 0; target < track.count; ++target) {
            weights[target] += sampled[track.offset + target] * weight;
        }
    }
}

// Each clip that fades out moves the value of each property that it keys from the value that the property holds toward its own by its share of the pose, as it moves the nodes.
void AnimatorComponent3D::Animator::queueProperties(Queue& waiting) {
    const std::span<const float> sampled = player->getValues();
    for (PropertyTrack& track : propertyTracks) {
        if (!track.component.isValid()) {
            continue;
        }

        const float* value = sampled.data() + track.offset;
        if (track.type == Track3D::Type::String) {
            const auto key = static_cast<std::size_t>(value[0]);
            if (track.writtenString == key) {
                continue;
            }
            track.writtenString = key;
        }

        waiting.propertyValues.push_back({.listeners = listeners, .component = track.component, .property = track.property, .value = keyedValue(track, value), .limited = track.limited});
    }

    // clang-format off
    leaving.visit([&](const LeavingClip& leaver, animation::LeavingClips<LeavingClip>::Part part) {
        const std::span<const float> values = leaver.player->getValues();
        for (const PropertyTrack& track : leaver.propertyTracks) {
            const bool steps = track.type == Track3D::Type::Boolean || track.type == Track3D::Type::String;
            if (!steps && track.component.isValid()) {
                waiting.propertyValues.push_back({.listeners = listeners, .component = track.component, .property = track.property, .value = keyedValue(track, values.data() + track.offset), .share = part.share, .limited = track.limited});
            }
        }
    });
    // clang-format on
}

core::Variant AnimatorComponent3D::Animator::keyedValue(const PropertyTrack& track, const float* value) {
    switch (track.type) {
    case Track3D::Type::Number:
        if (track.property->getKind() == core::Variant::Kind::Integer) {
            return core::Variant::fromInteger(std::llround(value[0]));
        }
        return core::Variant::fromNumber(value[0]);
    case Track3D::Type::Vec2:
        return core::Variant::fromVec2({value[0], value[1]});
    case Track3D::Type::Vec3:
        return core::Variant::fromVec3({value[0], value[1], value[2]});
    case Track3D::Type::Vec4:
        return core::Variant::fromVec4({value[0], value[1], value[2], value[3]});
    case Track3D::Type::Quat:
        return core::Variant::fromQuat({.x = value[0], .y = value[1], .z = value[2], .w = value[3]});
    case Track3D::Type::Color:
        return core::Variant::fromColor(math::Color::fromLinear({value[0], value[1], value[2], value[3]}));
    case Track3D::Type::Boolean:
        return core::Variant::fromBool(value[0] >= 0.5F);
    case Track3D::Type::String:
        return core::Variant::fromString(track.strings[static_cast<std::size_t>(value[0])]);
    case Track3D::Type::Weights:
        break;
    }

    return {};
}

core::Variant AnimatorComponent3D::Animator::mixValue(const core::Variant& from, const core::Variant& to, float share) {
    switch (to.getKind()) {
    case core::Variant::Kind::Number:
        return core::Variant::fromNumber(std::lerp(from.getNumber(), to.getNumber(), static_cast<double>(share)));
    case core::Variant::Kind::Integer:
        return core::Variant::fromInteger(std::llround(std::lerp(static_cast<double>(from.getInteger()), static_cast<double>(to.getInteger()), static_cast<double>(share))));
    case core::Variant::Kind::Vec2:
        return core::Variant::fromVec2(math::Vec2::lerp(from.getVec2(), to.getVec2(), share));
    case core::Variant::Kind::Vec3:
        return core::Variant::fromVec3(PoseBlend3D::overrideVector(from.getVec3(), to.getVec3(), share));
    case core::Variant::Kind::Vec4:
        return core::Variant::fromVec4(math::Vec4::lerp(from.getVec4(), to.getVec4(), share));
    case core::Variant::Kind::Dvec3:
        return core::Variant::fromDVec3(math::DVec3::lerp(from.getDVec3(), to.getDVec3(), static_cast<double>(share)));
    case core::Variant::Kind::Quat:
        return core::Variant::fromQuat(PoseBlend3D::overrideRotation(from.getQuat(), to.getQuat(), share));
    case core::Variant::Kind::Color:
        return core::Variant::fromColor(math::Color::lerp(from.getColor(), to.getColor(), share));
    case core::Variant::Kind::Null:
    case core::Variant::Kind::Boolean:
    case core::Variant::Kind::String:
    case core::Variant::Kind::Object:
    case core::Variant::Kind::List:
    case core::Variant::Kind::Map:
        break;
    }

    return to;
}

nodes3d::Node3D AnimatorComponent3D::Animator::findNode(const nodes3d::Node3D& root, std::string_view name) {
    if (root.getName() == name) {
        return root;
    }

    for (const nodes3d::Node3D& child : root.getChildren()) {
        nodes3d::Node3D found = findNode(child, name);
        if (found.isValid()) {
            return found;
        }
    }

    return {};
}

} // namespace haylen::animation3d
