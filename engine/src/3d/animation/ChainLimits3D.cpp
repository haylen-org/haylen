#include "haylen/3d/animation/ChainLimits3D.hpp"

#include <algorithm>
#include <format>
#include <span>
#include <stdexcept>
#include <utility>

#include "haylen/3d/animation/BoneChain3D.hpp"
#include "haylen/3d/animation/ModifierPose3D.hpp"
#include "haylen/3d/animation/Skeleton3D.hpp"
#include "haylen/core/JsonReader.hpp"

namespace haylen::animation3d {

ChainLimits3D::ChainLimits3D(std::map<std::string, JointLimit3D, std::less<>> value) : limits(std::move(value)) {}

void ChainLimits3D::bind(const Skeleton3D& skeleton, const BoneChain3D& chain) {
    const std::span<const std::size_t> bones = chain.getBones();
    for (const auto& [name, limit] : limits) {
        const std::optional<std::size_t> bone = skeleton.findBone(name);
        if (!bone || std::ranges::find(bones.begin(), bones.end() - 1, *bone) == bones.end() - 1) {
            throw std::invalid_argument(std::format("The chain from \"{}\" to \"{}\" limits the bone \"{}\", which is no joint above its tip.", chain.getRoot(), chain.getTip(), name));
        }
    }

    joints.assign(bones.size(), {});
    for (std::size_t index = 0; index + 1 < bones.size(); ++index) {
        const Skeleton3D::Bone& bone = skeleton.getBones()[bones[index]];
        const math::Vec3 next = skeleton.getBones()[bones[index + 1]].rest.position;
        const auto limit = limits.find(bone.name);
        joints[index] = {.limit = limit == limits.end() ? std::nullopt : std::optional<JointLimit3D>(limit->second), .rest = bone.rest.rotation, .axis = next.isZero() ? math::Vec3::up() : next.getNormalized()};
    }
}

void ChainLimits3D::clamp(ModifierPose3D& pose, std::size_t index, std::size_t bone) const {
    const Joint& joint = joints[index];
    if (!joint.limit) {
        return;
    }

    math::Transform3D local = pose.getTransform(bone);
    local.rotation = joint.limit->clamp(local.rotation, joint.rest, joint.axis);
    pose.setTransform(bone, local);
}

void ChainLimits3D::clamp(ModifierPose3D& pose, const BoneChain3D& chain) const {
    const std::span<const std::size_t> bones = chain.getBones();
    for (std::size_t index = 0; index + 1 < bones.size(); ++index) {
        clamp(pose, index, bones[index]);
    }
}

ChainLimits3D ChainLimits3D::read(const core::JsonReader& description) {
    std::map<std::string, JointLimit3D, std::less<>> value;
    if (const std::optional<core::JsonReader> limits = description.find("limits")) {
        limits->requireObject();
        for (const auto& [name, limit] : limits->getValue().items()) {
            value.insert_or_assign(name, JointLimit3D::read(limits->at(name)));
        }
    }

    return ChainLimits3D(std::move(value));
}

} // namespace haylen::animation3d
