#include "3d/animation/SkeletonRest3D.hpp"

#include <span>

#include "haylen/3d/animation/Skeleton3D.hpp"

namespace haylen::animation3d {

SkeletonRest3D::SkeletonRest3D(const Skeleton3D& rested) : skeleton(rested) {
    const std::span<const Skeleton3D::Bone> bones = skeleton.getBones();
    models.reserve(bones.size());
    for (const Skeleton3D::Bone& bone : bones) {
        models.push_back(bone.parent ? models[*bone.parent] * bone.rest : bone.rest);
    }
}

std::optional<math::Vec3> SkeletonRest3D::findForward(std::size_t bone) const {
    const std::span<const Skeleton3D::Bone> bones = skeleton.getBones();
    for (std::size_t child = bone + 1; child < bones.size(); ++child) {
        const math::Vec3 forward = models[child].position - models[bone].position;
        if (bones[child].parent == bone && !forward.isZero()) {
            return forward;
        }
    }

    return std::nullopt;
}

} // namespace haylen::animation3d
