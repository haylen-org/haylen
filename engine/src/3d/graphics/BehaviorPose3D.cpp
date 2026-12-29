#include "3d/graphics/BehaviorPose3D.hpp"

#include <algorithm>

#include "haylen/3d/animation/ModifierPose3D.hpp"
#include "haylen/3d/animation/Skeleton3D.hpp"
#include "haylen/math/Transform3D.hpp"

namespace haylen::graphics3d {

const BehaviorPose3D::Bone* BehaviorPose3D::find(std::string_view name) const noexcept {
    const auto found = std::ranges::find(bones, name, &Bone::name);
    return found != bones.end() ? &*found : nullptr;
}

BehaviorPose3D::Bone& BehaviorPose3D::take(std::string_view name, const animation3d::Skeleton3D& skeleton) {
    const auto found = std::ranges::find(bones, name, &Bone::name);
    return found != bones.end() ? *found : bones.emplace_back(Bone{.name = std::string(name), .place = skeleton.findBone(name)});
}

void BehaviorPose3D::bind(const animation3d::Skeleton3D& skeleton) {
    for (Bone& bone : bones) {
        bone.place = skeleton.findBone(bone.name);
    }
}

void BehaviorPose3D::apply(animation3d::ModifierPose3D& pose) {
    for (const Bone& bone : bones) {
        if (!bone.place) {
            continue;
        }

        math::Transform3D local = pose.getTransform(*bone.place);
        local.position = bone.position.value_or(local.position);
        local.rotation = bone.rotation.value_or(local.rotation);
        local.scale = bone.scale.value_or(local.scale);
        pose.setTransform(*bone.place, local);
    }
}

} // namespace haylen::graphics3d
