#include "haylen/3d/animation/LimitRotation3D.hpp"

#include <format>
#include <stdexcept>
#include <utility>

#include "haylen/3d/animation/ModifierPose3D.hpp"
#include "haylen/3d/animation/Skeleton3D.hpp"
#include "haylen/core/JsonReader.hpp"

namespace haylen::animation3d {

LimitRotation3D::LimitRotation3D(Settings value) : settings(std::move(value)) {
    if (settings.bones.empty()) {
        throw std::invalid_argument("A limit of rotations needs at least one bone with its limit.");
    }
}

void LimitRotation3D::bind(const Skeleton3D& skeleton) {
    std::vector<Joint> found;
    for (const auto& [name, limit] : settings.bones) {
        const std::optional<std::size_t> bone = skeleton.findBone(name);
        if (!bone) {
            throw std::invalid_argument(std::format("The limit of rotations names the bone \"{}\", which the skeleton lacks.", name));
        }
        found.push_back({.bone = *bone, .limit = limit, .rest = skeleton.getBones()[*bone].rest.rotation});
    }

    joints = std::move(found);
}

void LimitRotation3D::apply(ModifierPose3D& pose) {
    for (const Joint& joint : joints) {
        math::Transform3D local = pose.getTransform(joint.bone);
        local.rotation = joint.limit.clamp(local.rotation, joint.rest, pose.getBoneAxis(joint.bone));
        pose.setTransform(joint.bone, local);
    }
}

std::shared_ptr<LimitRotation3D> LimitRotation3D::read(const core::JsonReader& description) {
    description.requireObject({"kind", "bones"});
    const core::JsonReader bones = description.at("bones");
    bones.requireObject();
    Settings value;
    for (const auto& [name, limit] : bones.getValue().items()) {
        value.bones.insert_or_assign(name, JointLimit3D::read(bones.at(name)));
    }

    return std::make_shared<LimitRotation3D>(std::move(value));
}

} // namespace haylen::animation3d
