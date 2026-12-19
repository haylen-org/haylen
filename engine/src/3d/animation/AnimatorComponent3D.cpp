#include "3d/animation/AnimatorComponent3D.hpp"

#include <algorithm>
#include <cmath>
#include <memory>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

#include "haylen/3d/animation/Track3D.hpp"
#include "haylen/3d/nodes/ComponentStore3D.hpp"
#include "haylen/3d/nodes/NodeTree3D.hpp"
#include "haylen/math/Quat.hpp"
#include "haylen/math/Transform3D.hpp"
#include "haylen/math/Vec3.hpp"

namespace haylen::animation3d {

AnimatorComponent3D::AnimatorComponent3D() : properties{Property{.name = "clip", .kind = Kind::String, .defaultValue = "", .description = "The name of the clip that plays, which waits until the animator holds a clip of that name."}, Property{.name = "time", .kind = Kind::Number, .defaultValue = 0.0F, .description = "The time in the clip, in seconds."}, Property{.name = "speed", .kind = Kind::Number, .defaultValue = 1.0F, .description = "How fast the clip plays, negative to play it backward."}, Property{.name = "loop", .kind = Kind::String, .defaultValue = "loop", .description = "What happens at the ends of the clip: \"loop\", \"once\" or \"pingPong\"."}, Property{.name = "paused", .kind = Kind::Boolean, .defaultValue = false, .description = "Whether the time stands still."}} {}

AnimatorComponent3D::Target AnimatorComponent3D::find(const nodes3d::Component3D& component) {
    const nodes3d::Node3D& node = component.getNode();
    const nodes3d::ComponentStore3D::Place place = node.getTree().getComponents().locate(node, *component.getType());
    auto& pool = static_cast<Pool&>(place.pool);
    return {.pool = pool, .animator = pool.at(place.index)};
}

std::unique_ptr<nodes3d::ComponentPool3D> AnimatorComponent3D::createPool(nodes3d::NodeTree3D&) const {
    return std::make_unique<Pool>(queue);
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
            pending.listeners->completed.emit();
        }
    }

    queue->delivering.clear();
}

AnimatorComponent3D::Pool::~Pool() {
    for (const std::unique_ptr<Animator>& animator : animators) {
        animator->listeners->alive = false;
    }
}

void AnimatorComponent3D::Pool::add(const nodes3d::Node3D& node, const core::Json& options) {
    if (!options.is_object()) {
        throw std::invalid_argument("The options of an animator are an object of its properties.");
    }

    auto animator = std::make_unique<Animator>();
    animator->node = node;
    for (const auto& [property, value] : options.items()) {
        if (property == "clip") {
            if (!value.is_string()) {
                throw std::invalid_argument("The animator property \"clip\" takes the name of a clip.");
            }

            animator->clip = value.get<std::string>();
            continue;
        }

        write(*animator, property, value);
    }

    animators.push_back(std::move(animator));
    start(*animators.back());
}

void AnimatorComponent3D::Pool::remove(std::size_t index) {
    animators[index]->listeners->alive = false;
    animators[index] = std::move(animators.back());
    animators.pop_back();
}

core::Json AnimatorComponent3D::Pool::get(std::size_t index, std::string_view property) const {
    return read(*animators[index], property);
}

void AnimatorComponent3D::Pool::set(std::size_t index, std::string_view property, const core::Json& value) {
    Animator& animator = *animators[index];
    if (property == "clip") {
        if (!value.is_string()) {
            throw std::invalid_argument("The animator property \"clip\" takes the name of a clip.");
        }

        setClip(animator, value.get<std::string>());
        return;
    }

    write(animator, property, value);
}

core::Json AnimatorComponent3D::Pool::save(std::size_t index) const {
    const Animator& animator = *animators[index];
    return {{"clip", read(animator, "clip")}, {"time", read(animator, "time")}, {"speed", read(animator, "speed")}, {"loop", read(animator, "loop")}, {"paused", read(animator, "paused")}};
}

// The copy shares the clips and the skeleton, starts from the pose and the time of the original, and binds the tracks to the nodes of its own subtree.
void AnimatorComponent3D::Pool::copy(std::size_t index, const nodes3d::Node3D& node) {
    const Animator& source = *animators[index];
    auto animator = std::make_unique<Animator>();
    animator->node = node;
    animator->clips = source.clips;
    animator->clip = source.clip;
    animator->options = source.options;
    if (source.player) {
        animator->options = {.loop = source.player->getLoop(), .speed = source.player->getSpeed(), .paused = source.player->isPaused(), .time = source.player->getTime()};
    }

    animator->skeleton = source.skeleton;
    animator->pose = source.pose;
    animators.push_back(std::move(animator));
    start(*animators.back());
}

void AnimatorComponent3D::Pool::run(Phase, const Batch& batch) {
    for (std::size_t index = 0; index < batch.nodes.size(); ++index) {
        Animator& animator = *animators[index];
        if (batch.active[index] == 0 || !animator.player) {
            continue;
        }

        animator.player->update(batch.deltaSeconds);
        if (animator.pose) {
            writeBones(animator);
        }

        writeNodes(animator);
    }
}

bool AnimatorComponent3D::Pool::isAnimating(std::span<const std::uint8_t> active) const {
    for (std::size_t index = 0; index < animators.size(); ++index) {
        const Animator& animator = *animators[index];
        if (active[index] != 0 && animator.player && animator.player->isMoving()) {
            return true;
        }
    }

    return false;
}

std::shared_ptr<const Clip3D> AnimatorComponent3D::Pool::findClip(const Animator& animator, std::string_view name) noexcept {
    const auto found = std::ranges::find_if(animator.clips, [name](const std::shared_ptr<const Clip3D>& clip) { return clip->getName() == name; });
    return found != animator.clips.end() ? *found : nullptr;
}

void AnimatorComponent3D::Pool::setClip(Animator& animator, std::string_view name) {
    if (!name.empty() && !findClip(animator, name)) {
        throw std::invalid_argument("The animator of \"" + animator.node.getPath() + "\" holds no clip named \"" + std::string(name) + "\". Add the clip to the animator first.");
    }

    animator.clip = name;
    animator.options.time.reset();
    start(animator);
}

void AnimatorComponent3D::Pool::setSkeleton(Animator& animator, std::shared_ptr<const Skeleton3D> skeleton) {
    animator.skeleton = std::move(skeleton);
    animator.pose.reset();
    if (animator.skeleton) {
        animator.pose.emplace(animator.skeleton);
        animator.pose->computeModelMatrices();
    }

    if (animator.player) {
        bind(animator);
    }
}

// The way the last clip played carries over to the next one, which starts at the time the animator was given or at its start.
void AnimatorComponent3D::Pool::start(Animator& animator) {
    if (animator.player) {
        animator.options.loop = animator.player->getLoop();
        animator.options.speed = animator.player->getSpeed();
        animator.options.paused = animator.player->isPaused();
    }

    animator.player.reset();
    animator.boneTracks.clear();
    animator.nodeTracks.clear();
    std::shared_ptr<const Clip3D> clip = findClip(animator, animator.clip);
    if (!clip) {
        return;
    }

    animator.player = std::make_unique<ClipPlayer3D>(std::move(clip), animator.options);
    animator.options.time.reset();

    ClipPlayer3D* player = animator.player.get();
    // clang-format off
    (void)player->eventFired.connect([events = queue.get(), listeners = animator.listeners, player](const Clip3D::Event& event) {
        events->pending.push_back({.listeners = listeners, .clip = player->getClipPointer(), .event = &event});
    });
    (void)player->completed.connect([events = queue.get(), listeners = animator.listeners, player] {
        events->pending.push_back({.listeners = listeners, .clip = player->getClipPointer(), .event = nullptr});
    });
    // clang-format on
    bind(animator);
}

void AnimatorComponent3D::Pool::bind(Animator& animator) {
    animator.boneTracks.clear();
    animator.nodeTracks.clear();
    const Clip3D& clip = animator.player->getClip();
    const std::span<const Track3D> tracks = clip.getTracks();
    for (std::size_t index = 0; index < tracks.size(); ++index) {
        const Track3D& track = tracks[index];
        const std::optional<Part> part = partOf(track);
        if (!part) {
            continue;
        }

        const std::size_t offset = clip.getValueOffset(index);
        if (animator.skeleton) {
            if (const std::optional<std::size_t> bone = animator.skeleton->findBone(track.getTarget())) {
                animator.boneTracks.push_back({.offset = offset, .bone = *bone, .part = *part});
                continue;
            }
        }

        nodes3d::Node3D node = findNode(animator.node, track.getTarget());
        if (node.isValid()) {
            animator.nodeTracks.push_back({.offset = offset, .node = std::move(node), .part = *part});
        }
    }
}

std::optional<AnimatorComponent3D::Part> AnimatorComponent3D::Pool::partOf(const Track3D& track) noexcept {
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

core::Json AnimatorComponent3D::Pool::read(const Animator& animator, std::string_view property) {
    if (property == "clip") {
        return animator.clip;
    }
    if (property == "time") {
        return animator.player ? animator.player->getTime() : animator.options.time.value_or(0.0F);
    }
    if (property == "speed") {
        return animator.player ? animator.player->getSpeed() : animator.options.speed;
    }
    if (property == "loop") {
        return core::EnumNames<ClipPlayer3D::Loop>::name(animator.player ? animator.player->getLoop() : animator.options.loop);
    }
    if (property == "paused") {
        return animator.player ? animator.player->isPaused() : animator.options.paused;
    }

    throw std::invalid_argument(unknown(property));
}

void AnimatorComponent3D::Pool::write(Animator& animator, std::string_view property, const core::Json& value) {
    if (property == "time") {
        if (!value.is_number()) {
            throw std::invalid_argument("The animator property \"time\" takes a number of seconds.");
        }

        setTime(animator, value.get<float>());
        return;
    }
    if (property == "speed") {
        if (!value.is_number()) {
            throw std::invalid_argument("The animator property \"speed\" takes a number.");
        }

        setSpeed(animator, value.get<float>());
        return;
    }
    if (property == "loop") {
        const std::optional<ClipPlayer3D::Loop> loop = value.is_string() ? core::EnumNames<ClipPlayer3D::Loop>::fromName(value.get<std::string>()) : std::nullopt;
        if (!loop) {
            throw std::invalid_argument("The animator property \"loop\" takes \"loop\", \"once\" or \"pingPong\".");
        }

        setLoop(animator, *loop);
        return;
    }
    if (property == "paused") {
        if (!value.is_boolean()) {
            throw std::invalid_argument("The animator property \"paused\" takes true or false.");
        }

        setPaused(animator, value.get<bool>());
        return;
    }

    throw std::invalid_argument(unknown(property));
}

void AnimatorComponent3D::Pool::setTime(Animator& animator, float value) {
    if (animator.player) {
        animator.player->setTime(value);
        return;
    }
    if (!std::isfinite(value) || value < 0.0F) {
        throw std::invalid_argument("The time of an animator is a finite number of seconds from zero, while it was given " + std::to_string(value) + ".");
    }

    animator.options.time = value;
}

void AnimatorComponent3D::Pool::setSpeed(Animator& animator, float value) {
    if (animator.player) {
        animator.player->setSpeed(value);
        return;
    }
    if (!std::isfinite(value)) {
        throw std::invalid_argument("The speed of an animator is a finite number.");
    }

    animator.options.speed = value;
}

void AnimatorComponent3D::Pool::setLoop(Animator& animator, ClipPlayer3D::Loop value) noexcept {
    if (animator.player) {
        animator.player->setLoop(value);
        return;
    }

    animator.options.loop = value;
}

void AnimatorComponent3D::Pool::setPaused(Animator& animator, bool value) noexcept {
    if (animator.player) {
        animator.player->setPaused(value);
        return;
    }

    animator.options.paused = value;
}

std::string AnimatorComponent3D::Pool::unknown(std::string_view property) {
    return "An animator has no property \"" + std::string(property) + "\". It takes \"clip\", \"time\", \"speed\", \"loop\" and \"paused\".";
}

void AnimatorComponent3D::Pool::writeBones(Animator& animator) {
    const std::span<const float> values = animator.player->getValues();
    const std::span<math::Transform3D> local = animator.pose->getLocalTransforms();
    for (const BoneTrack& track : animator.boneTracks) {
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

    animator.pose->computeModelMatrices();
}

void AnimatorComponent3D::Pool::writeNodes(const Animator& animator) {
    const std::span<const float> values = animator.player->getValues();
    for (const NodeTrack& track : animator.nodeTracks) {
        if (!track.node.isValid()) {
            continue;
        }

        nodes3d::Node3D node = track.node;
        const float* value = values.data() + track.offset;
        switch (track.part) {
        case Part::Position:
            node.setPosition({value[0], value[1], value[2]});
            break;
        case Part::Rotation:
            node.setRotation({.x = value[0], .y = value[1], .z = value[2], .w = value[3]});
            break;
        case Part::Scale:
            node.setScale({value[0], value[1], value[2]});
            break;
        }
    }
}

nodes3d::Node3D AnimatorComponent3D::Pool::findNode(const nodes3d::Node3D& root, std::string_view name) {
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
