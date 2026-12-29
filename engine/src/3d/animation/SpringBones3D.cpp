#include "haylen/3d/animation/SpringBones3D.hpp"

#include <algorithm>
#include <cmath>
#include <format>
#include <stdexcept>
#include <utility>

#include "haylen/3d/animation/ModifierPose3D.hpp"
#include "haylen/3d/animation/Skeleton3D.hpp"
#include "haylen/core/JsonReader.hpp"
#include "haylen/math/Math.hpp"
#include "haylen/math/Quat.hpp"
#include "haylen/math/Segment3D.hpp"

namespace haylen::animation3d {

SpringBones3D::SpringBones3D(Settings value) : settings(std::move(value)) {
    if (settings.chains.empty()) {
        throw std::invalid_argument("Spring bones need at least one chain.");
    }

    if (!isAmount(settings.stiffness) || !isAmount(settings.damping) || !isAmount(settings.radius)) {
        throw std::invalid_argument("Spring bones need a stiffness, a damping and a radius of at least zero.");
    }

    if (!std::isfinite(settings.gravity.x) || !std::isfinite(settings.gravity.y) || !std::isfinite(settings.gravity.z)) {
        throw std::invalid_argument("Spring bones need a gravity of finite numbers.");
    }

    for (const Collider& collider : settings.colliders) {
        if (!std::isfinite(collider.radius) || collider.radius <= 0.0F) {
            throw std::invalid_argument(std::format("The collider of spring bones on the bone \"{}\" needs a radius above zero meters.", collider.bone));
        }
    }
}

void SpringBones3D::bind(const Skeleton3D& skeleton) {
    std::vector<Segment> found;
    for (BoneChain3D& chain : settings.chains) {
        chain.bind(skeleton);
        const std::span<const std::size_t> bones = chain.getBones();
        for (std::size_t index = 0; index + 1 < bones.size(); ++index) {
            const std::optional<std::size_t> above = index == 0 ? std::nullopt : std::optional<std::size_t>(found.size() - 1);
            found.push_back({.bone = bones[index], .child = bones[index + 1], .above = above});
        }
    }

    std::vector<std::size_t> bones;
    for (const Collider& collider : settings.colliders) {
        const std::optional<std::size_t> bone = skeleton.findBone(collider.bone);
        if (!bone) {
            throw std::invalid_argument(std::format("The collider of spring bones names the bone \"{}\", which the skeleton lacks.", collider.bone));
        }
        bones.push_back(*bone);
    }

    segments = std::move(found);
    animated.assign(segments.size(), {});
    colliderBones = std::move(bones);
    placed.assign(colliderBones.size(), {});
    reset();
}

// A long frame runs as several equal steps, each no longer than `kStep` unless the frame outlasts `kMaxSteps` of them, so the springs never skip time. The bones then turn from the root of each chain down toward the points, so each turn carries the bones under it along.
void SpringBones3D::apply(ModifierPose3D& pose) {
    measure(pose);
    if (!started) {
        for (std::size_t index = 0; index < segments.size(); ++index) {
            const Animated& rest = animated[index];
            segments[index].current = rest.head + rest.direction * rest.length;
            segments[index].velocity = {};
        }
        started = true;
    }

    const float seconds = pose.getDeltaSeconds();
    if (seconds > 0.0F) {
        const std::size_t steps = std::clamp<std::size_t>(static_cast<std::size_t>(std::ceil(seconds / kStep)), 1, kMaxSteps);
        for (std::size_t count = 0; count < steps; ++count) {
            step(seconds / static_cast<float>(steps));
        }
    }

    const math::Transform3D& world = pose.getWorld();
    for (const Segment& segment : segments) {
        const math::Vec3 joint = pose.getModelTransform(segment.bone).position;
        const math::Vec3 now = pose.getModelTransform(segment.child).position - joint;
        const math::Vec3 wanted = world.applyInverse(segment.current) - joint;
        if (now.getLength() > 1e-6F && wanted.getLength() > 1e-6F) {
            pose.rotateModel(segment.bone, math::Quat::between(now, wanted));
        }
    }
}

void SpringBones3D::measure(ModifierPose3D& pose) {
    const math::Transform3D& world = pose.getWorld();
    for (std::size_t index = 0; index < segments.size(); ++index) {
        const math::Vec3 head = world.apply(pose.getModelTransform(segments[index].bone).position);
        const math::Vec3 tail = world.apply(pose.getModelTransform(segments[index].child).position);
        const math::Vec3 along = tail - head;
        const float length = along.getLength();
        animated[index] = {.head = head, .direction = length > 1e-6F ? along / length : math::Vec3::up(), .length = length};
    }

    for (std::size_t index = 0; index < colliderBones.size(); ++index) {
        const Collider& collider = settings.colliders[index];
        const math::Transform3D on = world * pose.getModelTransform(colliderBones[index]);
        const math::Vec3 start = on.apply(collider.offset);
        placed[index] = {.start = start, .end = collider.end ? on.apply(*collider.end) : start, .radius = collider.radius + settings.radius};
    }
}

// Each point moves by what it kept of its velocity, which the steps of frames of any length share, the pull back toward where the clips put it and gravity, then keeps the length of its bone from the point above it and leaves the colliders.
void SpringBones3D::step(float seconds) {
    const float keep = math::Math::exp(-settings.damping * seconds);
    const float squared = seconds * seconds;
    swinging = false;
    for (std::size_t index = 0; index < segments.size(); ++index) {
        Segment& segment = segments[index];
        const Animated& rest = animated[index];
        const math::Vec3 head = segment.above ? segments[*segment.above].current : rest.head;
        const math::Vec3 wanted = head + rest.direction * rest.length;
        const math::Vec3 pull = (wanted - segment.current) * settings.stiffness + settings.gravity;
        const math::Vec3 moved = segment.current + segment.velocity * (keep * seconds) + pull * squared;
        const math::Vec3 next = collide(moved, head, rest.length);
        segment.velocity = (next - segment.current) / seconds;
        segment.current = next;
        swinging = swinging || isSwinging(segment);
    }
}

math::Vec3 SpringBones3D::collide(math::Vec3 point, math::Vec3 head, float length) const {
    math::Vec3 result = keepLength(point, head, length);
    for (const Placed& collider : placed) {
        const math::Vec3 closest = math::Segment3D{.start = collider.start, .end = collider.end}.getClosestPoint(result);
        const math::Vec3 away = result - closest;
        const float distance = away.getLength();
        if (distance < collider.radius) {
            const math::Vec3 normal = distance > 1e-6F ? away / distance : math::Vec3::up();
            result = keepLength(closest + normal * collider.radius, head, length);
        }
    }

    return result;
}

math::Vec3 SpringBones3D::keepLength(math::Vec3 point, math::Vec3 head, float length) {
    const math::Vec3 along = point - head;
    return along.isZero() ? point : head + along.getNormalized() * length;
}

bool SpringBones3D::isSwinging(const Segment& segment) noexcept {
    return segment.velocity.getLength() * kStep > kRest;
}

bool SpringBones3D::isAmount(float amount) {
    return std::isfinite(amount) && amount >= 0.0F;
}

void SpringBones3D::shiftOrigin(const math::DVec3& offset) {
    SkeletonModifier3D::shiftOrigin(offset);
    for (Segment& segment : segments) {
        segment.current = offset.rebase(segment.current);
    }
}

void SpringBones3D::reset() {
    started = false;
    swinging = false;
}

void SpringBones3D::save(std::vector<float>& values) const {
    values.clear();
    values.push_back(started ? 1.0F : 0.0F);
    for (const Segment& segment : segments) {
        values.insert(values.end(), {segment.current.x, segment.current.y, segment.current.z, segment.velocity.x, segment.velocity.y, segment.velocity.z});
    }
}

void SpringBones3D::restore(std::span<const float> values) {
    if (values.size() != 1 + segments.size() * 6) {
        throw std::invalid_argument(std::format("The spring bones keep {} values for their joints, not {}.", 1 + segments.size() * 6, values.size()));
    }

    started = values[0] != 0.0F;
    swinging = false;
    for (std::size_t index = 0; index < segments.size(); ++index) {
        const float* at = values.data() + 1 + index * 6;
        segments[index].current = {at[0], at[1], at[2]};
        segments[index].velocity = {at[3], at[4], at[5]};
        swinging = swinging || isSwinging(segments[index]);
    }
}

std::shared_ptr<SpringBones3D> SpringBones3D::read(const core::JsonReader& description) {
    description.requireObject({"kind", "chains", "stiffness", "damping", "gravity", "radius", "colliders"});
    Settings value;
    const core::JsonReader chains = description.at("chains");
    chains.requireList();
    for (std::size_t index = 0; index < chains.size(); ++index) {
        const core::JsonReader chain = chains.item(index);
        chain.requireObject({"root", "tip"});
        value.chains.push_back(BoneChain3D::read(chain));
    }

    value.stiffness = description.readFloat("stiffness", value.stiffness);
    value.damping = description.readFloat("damping", value.damping);
    value.radius = description.readFloat("radius", value.radius);
    if (const std::optional<core::JsonReader> gravity = description.find("gravity")) {
        value.gravity = gravity->readVec3();
    }

    if (const std::optional<core::JsonReader> colliders = description.find("colliders")) {
        colliders->requireList();
        for (std::size_t index = 0; index < colliders->size(); ++index) {
            const core::JsonReader entry = colliders->item(index);
            entry.requireObject({"bone", "radius", "offset", "end"});
            Collider collider{.bone = entry.at("bone").readText()};
            collider.radius = entry.readFloat("radius", collider.radius);
            if (const std::optional<core::JsonReader> offset = entry.find("offset")) {
                collider.offset = offset->readVec3();
            }
            if (const std::optional<core::JsonReader> end = entry.find("end")) {
                collider.end = end->readVec3();
            }
            value.colliders.push_back(std::move(collider));
        }
    }

    return std::make_shared<SpringBones3D>(std::move(value));
}

} // namespace haylen::animation3d
