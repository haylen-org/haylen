#include "haylen/3d/animation/SplineIk3D.hpp"

#include <algorithm>
#include <cmath>
#include <optional>
#include <span>
#include <utility>

#include "haylen/3d/animation/ModifierPose3D.hpp"
#include "haylen/3d/animation/Skeleton3D.hpp"
#include "haylen/core/JsonReader.hpp"
#include "haylen/math/Quat.hpp"

namespace haylen::animation3d {

SplineIk3D::SplineIk3D(Settings value) : settings(std::move(value)) {}

// The direction in which the chain ends at rest is the rest offset of the tip turned by the rest rotations of every bone above it.
void SplineIk3D::bind(const Skeleton3D& skeleton) {
    settings.chain.bind(skeleton);
    const std::span<const std::size_t> bones = settings.chain.getBones();
    const std::span<const Skeleton3D::Bone> all = skeleton.getBones();
    math::Vec3 end = all[bones.back()].rest.position;
    for (std::optional<std::size_t> bone = all[bones.back()].parent; bone; bone = all[*bone].parent) {
        end = all[*bone].rest.rotation.rotate(end);
    }

    restEnd = end.isZero() ? math::Vec3::up() : end.getNormalized();
    points.resize(bones.size());
}

// The handles of the curve lie a third of the distance from the root to the target along the direction of each end, which keeps the curve free of loops while it bends.
void SplineIk3D::apply(ModifierPose3D& pose) {
    const std::span<const std::size_t> bones = settings.chain.getBones();
    const math::Transform3D target = pose.resolve(getTarget());
    const math::Vec3 root = pose.getModel(bones[0]).position;
    const math::Vec3 first = pose.getModel(bones[1]).position - root;
    const math::Vec3 leave = first.isZero() ? math::Vec3::up() : first.getNormalized();
    const math::Vec3 arrive = target.rotation.rotate(restEnd);
    const float handle = (target.position - root).getLength() / 3.0F;
    sample(root, root + leave * handle, target.position - arrive * handle, target.position);

    std::size_t piece = 0;
    points.front() = root;
    for (std::size_t index = 1; index < bones.size(); ++index) {
        const float length = (pose.getModel(bones[index]).position - pose.getModel(bones[index - 1]).position).getLength();
        points[index] = place(points[index - 1], length, piece);
    }

    settings.chain.aim(pose, points);
}

void SplineIk3D::sample(math::Vec3 start, math::Vec3 leave, math::Vec3 arrive, math::Vec3 end) {
    for (std::size_t index = 0; index <= kSamples; ++index) {
        const float t = static_cast<float>(index) / static_cast<float>(kSamples);
        const float u = 1.0F - t;
        samples[index] = start * (u * u * u) + leave * (3.0F * u * u * t) + arrive * (3.0F * u * t * t) + end * (t * t * t);
    }
}

math::Vec3 SplineIk3D::place(math::Vec3 joint, float length, std::size_t& piece) const {
    for (; piece < kSamples; ++piece) {
        const math::Vec3 direction = samples[piece + 1] - samples[piece];
        if (!direction.isZero() && (samples[piece + 1] - joint).getLength() >= length) {
            return samples[piece] + direction * meet(samples[piece], direction, joint, length);
        }
    }

    const math::Vec3 last = samples[kSamples] - samples[kSamples - 1];
    const math::Vec3 onward = last.isZero() ? math::Vec3::up() : last.getNormalized();
    return samples[kSamples] + onward * meet(samples[kSamples], onward, joint, length);
}

// The center lies on the line or within the radius of its origin, so the larger root of the quadratic is the meeting ahead, and the discriminant falls below zero only by rounding.
float SplineIk3D::meet(math::Vec3 origin, math::Vec3 direction, math::Vec3 center, float radius) {
    const math::Vec3 offset = origin - center;
    const float a = direction.getLengthSquared();
    const float b = 2.0F * math::Vec3::dot(direction, offset);
    const float c = offset.getLengthSquared() - radius * radius;
    const float discriminant = std::max(0.0F, b * b - 4.0F * a * c);
    return (-b + std::sqrt(discriminant)) / (2.0F * a);
}

std::shared_ptr<SplineIk3D> SplineIk3D::read(const core::JsonReader& description) {
    description.requireObject({"kind", "root", "tip"});
    return std::make_shared<SplineIk3D>(Settings{.chain = BoneChain3D::read(description)});
}

} // namespace haylen::animation3d
