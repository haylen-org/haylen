#include "haylen/3d/animation/BoneChain3D.hpp"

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

namespace haylen::animation3d {

BoneChain3D::BoneChain3D(std::string rootBone, std::string tipBone) : root(std::move(rootBone)), tip(std::move(tipBone)) {}

void BoneChain3D::bind(const Skeleton3D& skeleton) {
    const std::optional<std::size_t> first = skeleton.findBone(root);
    const std::optional<std::size_t> last = skeleton.findBone(tip);
    if (!first || !last) {
        throw std::invalid_argument(std::format("The chain from \"{}\" to \"{}\" names the bone \"{}\", which the skeleton lacks.", root, tip, first ? tip : root));
    }

    std::vector<std::size_t> found{*last};
    while (found.back() != *first) {
        const std::optional<std::size_t> parent = skeleton.getBones()[found.back()].parent;
        if (!parent) {
            throw std::invalid_argument(std::format("The bone \"{}\" does not hang under the bone \"{}\", so the two make no chain.", tip, root));
        }

        found.push_back(*parent);
    }

    if (found.size() < 2) {
        throw std::invalid_argument(std::format("The chain of \"{}\" needs a tip below its root, not the root itself.", root));
    }

    std::ranges::reverse(found);
    bones = std::move(found);
}

// Each turn moves the bones under it along, so a bone turns from where its next joint lies now.
void BoneChain3D::aim(ModifierPose3D& pose, std::span<const math::Vec3> points) const {
    for (std::size_t index = 0; index + 1 < bones.size(); ++index) {
        const math::Vec3 joint = pose.getModelTransform(bones[index]).position;
        const math::Vec3 now = pose.getModelTransform(bones[index + 1]).position - joint;
        const math::Vec3 wanted = points[index + 1] - joint;
        if (now.getLength() > 1e-6F && wanted.getLength() > 1e-6F) {
            pose.rotateModel(bones[index], math::Quat::between(now, wanted));
        }
    }
}

void BoneChain3D::bendTowardPole(ModifierPose3D& pose, math::Vec3 goal, math::Vec3 pole) const {
    const math::Vec3 start = pose.getModelTransform(bones.front()).position;
    const math::Vec3 line = goal - start;
    if (bones.size() < 3 || line.getLength() <= 1e-6F) {
        return;
    }

    const math::Vec3 axis = line.getNormalized();
    const math::Vec3 side = pole - axis * math::Vec3::dot(pole, axis);
    if (side.getLength() <= 1e-6F) {
        return;
    }

    const math::Vec3 reached = pose.getModelTransform(bones.back()).position - start;
    if (reached.getLength() > 1e-6F) {
        pose.rotateModel(bones.front(), math::Quat::between(reached, line));
    }

    math::Vec3 bend;
    float farthest = 0.0F;
    float length = 0.0F;
    for (std::size_t index = 1; index < bones.size(); ++index) {
        const math::Vec3 joint = pose.getModelTransform(bones[index]).position - start;
        const math::Vec3 offset = joint - axis * math::Vec3::dot(joint, axis);
        bend += offset;
        farthest = std::max(farthest, offset.getLength());
        length += (pose.getModelTransform(bones[index]).position - pose.getModelTransform(bones[index - 1]).position).getLength();
    }

    if (farthest > length * 1e-3F) {
        turnAround(pose, bones.front(), axis, bend, side);
    } else if (line.getLength() < length) {
        arch(pose, axis, side.getNormalized(), line.getLength());
    }
}

// An arc whose bones close a polygon has its tip at its root, and the more it closes the nearer the tip comes, so halving the range of its angle finds the arc of the distance. Bones of different lengths leave the tip beside the line, onto which the first bone then turns it back.
void BoneChain3D::arch(ModifierPose3D& pose, math::Vec3 line, math::Vec3 side, float distance) const {
    float open = 0.0F;
    float closed = math::Math::kPi * static_cast<float>(bones.size() - 2) / static_cast<float>(bones.size() - 1);
    for (int halving = 0; halving < 20; ++halving) {
        const float angle = (open + closed) * 0.5F;
        (measureArc(pose, angle) > distance ? open : closed) = angle;
    }

    const math::Vec3 start = pose.getModelTransform(bones.front()).position;
    for (std::size_t index = 0; index + 1 < bones.size(); ++index) {
        const float angle = getArcAngle(index, closed);
        const math::Vec3 now = pose.getModelTransform(bones[index + 1]).position - pose.getModelTransform(bones[index]).position;
        if (now.getLength() > 1e-6F) {
            pose.rotateModel(bones[index], math::Quat::between(now, line * math::Math::cos(angle) + side * math::Math::sin(angle)));
        }
    }

    const math::Vec3 reached = pose.getModelTransform(bones.back()).position - start;
    if (reached.getLength() > 1e-6F) {
        pose.rotateModel(bones.front(), math::Quat::between(reached, line));
    }
}

float BoneChain3D::measureArc(ModifierPose3D& pose, float angle) const {
    float along = 0.0F;
    float across = 0.0F;
    for (std::size_t index = 0; index + 1 < bones.size(); ++index) {
        const float length = (pose.getModelTransform(bones[index + 1]).position - pose.getModelTransform(bones[index]).position).getLength();
        const float turned = getArcAngle(index, angle);
        along += length * math::Math::cos(turned);
        across += length * math::Math::sin(turned);
    }

    return std::sqrt(along * along + across * across);
}

float BoneChain3D::getArcAngle(std::size_t index, float angle) const noexcept {
    const auto last = static_cast<float>(bones.size() - 2);
    return angle * (1.0F - 2.0F * static_cast<float>(index) / last);
}

// The shortest turn between two opposite directions has no single axis, so the angle comes from the axis given, which keeps the tip on its line.
void BoneChain3D::turnAround(ModifierPose3D& pose, std::size_t bone, math::Vec3 axis, math::Vec3 from, math::Vec3 toward) {
    const math::Vec3 line = axis.getNormalized();
    const math::Vec3 now = from - line * math::Vec3::dot(from, line);
    const math::Vec3 wanted = toward - line * math::Vec3::dot(toward, line);
    if (now.getLength() <= 1e-6F || wanted.getLength() <= 1e-6F) {
        return;
    }

    const float angle = math::Math::atan2(math::Vec3::dot(line, math::Vec3::cross(now, wanted)), math::Vec3::dot(now, wanted));
    pose.rotateModel(bone, math::Quat::fromAxisAngle(line, angle));
}

BoneChain3D BoneChain3D::read(const core::JsonReader& description) {
    return {description.at("root").readText(), description.at("tip").readText()};
}

math::Vec3 BoneChain3D::readPole(const core::JsonReader& description) {
    const std::optional<core::JsonReader> pole = description.find("pole");
    return pole ? pole->readVec3() : math::Vec3{};
}

void BoneChain3D::requirePole(math::Vec3 pole) {
    if (!pole.isFinite()) {
        throw std::invalid_argument("The pole of a chain of bones needs a finite direction.");
    }
}

} // namespace haylen::animation3d
