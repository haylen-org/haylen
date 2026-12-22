#include "3d/animation/AnimatorComponent3D.hpp"

#include <algorithm>
#include <cmath>
#include <format>
#include <memory>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

#include "3d/animation/PoseBlend3D.hpp"
#include "haylen/3d/animation/Track3D.hpp"
#include "haylen/3d/nodes/NodeTree3D.hpp"
#include "haylen/math/Quat.hpp"
#include "haylen/math/Transform3D.hpp"
#include "haylen/math/Vec3.hpp"
#include "haylen/nodes/ComponentStore.hpp"

namespace haylen::animation3d {

AnimatorComponent3D::AnimatorComponent3D(core::TypeRegistry& types) : ComponentType(types.add<Animator>()) {}

void AnimatorComponent3D::Animator::describe(core::TypeBuilder<Animator>& type) {
    const core::TypeDescriptor::PropertyOptions saved{.flags = {.serialize = true, .inspect = true}};
    type.name("AnimatorComponent3D");
    type.defaults();
    type.property<&Animator::getClip, &Animator::setClip>("clip", saved);
    type.property<&Animator::getTime, &Animator::setTime>("time", {.flags = saved.flags, .unit = "seconds"});
    type.property<&Animator::getSpeed, &Animator::setSpeed>("speed", saved);
    type.property<&Animator::getLoop, &Animator::setLoop>("loop", saved);
    type.property<&Animator::isPaused, &Animator::setPaused>("paused", saved);
}

AnimatorComponent3D::Target AnimatorComponent3D::find(const nodes::Component& component) {
    const nodes::Node& node = component.getNode();
    const nodes::ComponentStore::Place place = node.getTree().getComponents().locate(node, *component.getType());
    auto& pool = static_cast<Pool&>(place.pool);
    return {.pool = pool, .animator = pool.at(place.index)};
}

std::unique_ptr<nodes::ComponentPool> AnimatorComponent3D::createPool(nodes::NodeTree&) const {
    return std::make_unique<Pool>(*this, queue);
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

AnimatorComponent3D::Pool::~Pool() {
    for (const std::unique_ptr<Animator>& animator : animators) {
        animator->listeners->alive = false;
    }
}

void AnimatorComponent3D::Pool::add(const nodes::Node& node) {
    auto animator = std::make_unique<Animator>();
    animator->node = nodes3d::Node3D::from(node);
    animator->queue = queue;
    animators.push_back(std::move(animator));
}

void AnimatorComponent3D::Pool::remove(std::size_t index) {
    animators[index]->listeners->alive = false;
    animators[index] = std::move(animators.back());
    animators.pop_back();
}

// The copy shares the clips and the skeleton, starts from the pose and the time of the original, and binds the tracks to the nodes of its own subtree.
void AnimatorComponent3D::Pool::copy(std::size_t index, const nodes::Node& node) {
    const Animator& source = *animators[index];
    auto animator = std::make_unique<Animator>();
    animator->node = nodes3d::Node3D::from(node);
    animator->queue = queue;
    animator->clips = source.clips;
    animator->clip = source.clip;
    animator->options = source.options;
    if (source.player) {
        animator->options = {.loop = source.player->getLoop(), .speed = source.player->getSpeed(), .paused = source.player->isPaused(), .time = source.player->getTime()};
    }

    animator->skeleton = source.skeleton;
    animator->pose = source.pose;
    animators.push_back(std::move(animator));
    Animator& made = *animators.back();
    made.start();
    for (const Layer& layer : source.layers) {
        made.layers.push_back({.name = layer.name, .settings = layer.settings, .target = layer.target, .rate = layer.rate});
        Layer& copied = made.layers.back();
        made.startLayer(copied);
        if (copied.player && layer.player) {
            copied.player->setTime(layer.player->getTime());
        }
    }
}

void AnimatorComponent3D::Pool::run(nodes::Phase, const Batch& batch) {
    for (std::size_t index = 0; index < batch.nodes.size(); ++index) {
        Animator& animator = *animators[index];
        const bool layered = std::ranges::any_of(animator.layers, [](const Layer& layer) { return layer.player != nullptr; });
        if (batch.active[index] == 0 || (!animator.player && !layered)) {
            continue;
        }

        if (animator.player) {
            animator.player->update(batch.deltaSeconds);
        }

        animator.advanceFade(batch.deltaSeconds);
        animator.advanceLayers(batch.deltaSeconds);
        if (animator.pose) {
            animator.writeBones();
        }
        if (animator.player) {
            animator.writeNodes();
        }
    }
}

// A layer that fades moves the pose while its weight changes, even with its clip at rest.
bool AnimatorComponent3D::Pool::isAnimating(std::span<const std::uint8_t> active) const {
    for (std::size_t index = 0; index < animators.size(); ++index) {
        const Animator& animator = *animators[index];
        if (active[index] == 0) {
            continue;
        }
        if (animator.player && animator.player->isMoving()) {
            return true;
        }
        if (animator.isHeld()) {
            continue;
        }
        if (animator.fading) {
            return true;
        }

        for (const Layer& layer : animator.layers) {
            if ((layer.player && layer.player->isMoving()) || layer.settings.weight != layer.target) {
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

void AnimatorComponent3D::Animator::setClip(std::string value) {
    clip = std::move(value);
    options.time.reset();
    start();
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
        return;
    }
    if (!std::isfinite(value)) {
        throw std::invalid_argument("The speed of an animator is a finite number.");
    }

    options.speed = value;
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

    skeleton = std::move(value);
    pose.reset();
    if (skeleton) {
        pose.emplace(skeleton);
        pose->computeModelMatrices();
    }

    if (player) {
        bind();
    }
    for (Layer& layer : layers) {
        bindLayer(layer);
    }
}

// The way the last clip played carries over to the next one, which starts at the time the animator was given or at its start.
void AnimatorComponent3D::Animator::start() {
    if (player) {
        options.loop = player->getLoop();
        options.speed = player->getSpeed();
        options.paused = player->isPaused();
    }

    player.reset();
    boneTracks.clear();
    nodeTracks.clear();
    fading.reset();
    fadingBoneTracks.clear();
    fadingNodeTracks.clear();
    std::shared_ptr<const Clip3D> playing = findClip(clip);
    if (!playing) {
        return;
    }

    player = std::make_unique<ClipPlayer3D>(std::move(playing), options);
    options.time.reset();

    connect(*player);
    bind();
}

// The clip that played goes on from its time in a player of its own, which no listener hears, and the way it played carries over to the new clip as `start` carries it.
void AnimatorComponent3D::Animator::crossFade(std::string name, float seconds) {
    std::unique_ptr<ClipPlayer3D> leaving;
    if (seconds > 0.0F && player) {
        leaving = std::make_unique<ClipPlayer3D>(player->getClipPointer(), ClipPlayer3D::Options{.loop = player->getLoop(), .speed = player->getSpeed(), .paused = player->isPaused(), .time = player->getTime()});
    }

    setClip(std::move(name));
    if (!leaving || !player) {
        return;
    }

    fading = std::move(leaving);
    fade = 0.0F;
    fadeDuration = seconds;
    bindTracks(fading->getClip(), fadingBoneTracks, fadingNodeTracks);
}

void AnimatorComponent3D::Animator::connect(ClipPlayer3D& played) const {
    // clang-format off
    (void)played.eventFired.connect([events = queue.get(), held = listeners, started = &played](const animation::Event& event) {
        events->pending.push_back({.listeners = held, .clip = started->getClipPointer(), .event = &event});
    });
    (void)played.completed.connect([events = queue.get(), held = listeners, started = &played](const animation::Event& ended) {
        events->pending.push_back({.listeners = held, .clip = started->getClipPointer(), .event = nullptr, .time = ended.time});
    });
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
void AnimatorComponent3D::Animator::bindLayer(Layer& layer) const {
    layer.boneTracks.clear();
    if (!skeleton || !layer.player) {
        return;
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

bool AnimatorComponent3D::Animator::isHeld() const noexcept {
    return player ? player->isPaused() : options.paused;
}

void AnimatorComponent3D::Animator::advanceLayers(float deltaSeconds) {
    const float step = isHeld() ? 0.0F : deltaSeconds;
    for (Layer& layer : layers) {
        if (layer.player) {
            layer.player->update(step);
        }

        float& weight = layer.settings.weight;
        if (weight < layer.target) {
            weight = std::min(layer.target, weight + layer.rate * step);
        } else if (weight > layer.target) {
            weight = std::max(layer.target, weight - layer.rate * step);
        }
    }
}

void AnimatorComponent3D::Animator::advanceFade(float deltaSeconds) {
    if (!fading) {
        return;
    }

    const float step = isHeld() ? 0.0F : deltaSeconds;
    fading->update(step);
    fade += step;
    if (fade >= fadeDuration) {
        fading.reset();
        fadingBoneTracks.clear();
        fadingNodeTracks.clear();
    }
}

// A crossfade of the state plays its clip that fades out again by name, and a player of that clip goes on playing, so a restore of the same crossfade allocates nothing.
void AnimatorComponent3D::Animator::restoreFade(const Animator3D::State& state) {
    fade = state.fade;
    fadeDuration = state.fadeDuration;
    if (!state.player || !state.fadingPlayer) {
        fading.reset();
        fadingBoneTracks.clear();
        fadingNodeTracks.clear();
        return;
    }

    if (!fading || fading->getClip().getName() != state.fading) {
        fading = std::make_unique<ClipPlayer3D>(findClip(state.fading), ClipPlayer3D::Options{});
        bindTracks(fading->getClip(), fadingBoneTracks, fadingNodeTracks);
    }
    fading->restore(*state.fadingPlayer);
}

void AnimatorComponent3D::Animator::bind() {
    bindTracks(player->getClip(), boneTracks, nodeTracks);
    if (fading) {
        bindTracks(fading->getClip(), fadingBoneTracks, fadingNodeTracks);
    }
}

void AnimatorComponent3D::Animator::bindTracks(const Clip3D& played, std::vector<BoneTrack>& bones, std::vector<NodeTrack>& nodes) const {
    bones.clear();
    nodes.clear();
    const std::span<const Track3D> tracks = played.getTracks();
    for (std::size_t index = 0; index < tracks.size(); ++index) {
        const Track3D& track = tracks[index];
        const std::optional<Part> part = partOf(track);
        if (!part) {
            continue;
        }

        const std::size_t offset = played.getValueOffset(index);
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

// The bones start each update from their rest pose, so a bone that no clip moves stands at its rest and an additive layer adds to it once.
void AnimatorComponent3D::Animator::writeBones() {
    pose->setRest();
    const std::span<const float> values = player ? player->getValues() : std::span<const float>();
    const std::span<math::Transform3D> local = pose->getLocalTransforms();
    for (const BoneTrack& track : boneTracks) {
        const float* value = values.data() + track.offset;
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

    writeFading();
    writeLayers();
    pose->computeModelMatrices();
}

float AnimatorComponent3D::Animator::getFadingShare() const noexcept {
    return fadeDuration > 0.0F ? 1.0F - std::min(1.0F, fade / fadeDuration) : 0.0F;
}

// The clip that fades out moves each bone it holds from the value of the playing clip toward its own by the share of the fade that is left, as an override layer does.
void AnimatorComponent3D::Animator::writeFading() {
    if (!fading) {
        return;
    }

    const float share = getFadingShare();
    const std::span<const float> values = fading->getValues();
    const std::span<math::Transform3D> local = pose->getLocalTransforms();
    for (const BoneTrack& track : fadingBoneTracks) {
        const float* value = values.data() + track.offset;
        math::Transform3D& bone = local[track.bone];
        switch (track.part) {
        case Part::Position:
            bone.position = PoseBlend3D::overrideVector(bone.position, {value[0], value[1], value[2]}, share);
            break;
        case Part::Rotation:
            bone.rotation = PoseBlend3D::overrideRotation(bone.rotation, {.x = value[0], .y = value[1], .z = value[2], .w = value[3]}, share);
            break;
        case Part::Scale:
            bone.scale = PoseBlend3D::overrideVector(bone.scale, {value[0], value[1], value[2]}, share);
            break;
        }
    }
}

void AnimatorComponent3D::Animator::writeLayers() {
    const std::span<math::Transform3D> local = pose->getLocalTransforms();
    for (const Layer& layer : layers) {
        if (!layer.player || layer.settings.weight <= 0.0F) {
            continue;
        }

        const bool additive = layer.settings.mode == Animator3D::Layer::Mode::Additive;
        const std::span<const float> values = layer.player->getValues();
        for (const BoneTrack& track : layer.boneTracks) {
            const float share = layer.settings.weight * track.share;
            const float* value = values.data() + track.offset;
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
    const std::span<const float> values = player->getValues();
    for (const NodeTrack& track : nodeTracks) {
        if (!track.node.isValid()) {
            continue;
        }

        nodes3d::Node3D moved = track.node;
        const float* value = values.data() + track.offset;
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

    if (!fading) {
        return;
    }

    const float share = getFadingShare();
    const std::span<const float> fadingValues = fading->getValues();
    for (const NodeTrack& track : fadingNodeTracks) {
        if (!track.node.isValid()) {
            continue;
        }

        nodes3d::Node3D moved = track.node;
        const float* value = fadingValues.data() + track.offset;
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
