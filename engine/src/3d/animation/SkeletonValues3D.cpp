#include "haylen/3d/animation/SkeletonValues3D.hpp"

namespace haylen::animation3d {

Skeleton3DClient::Transform SkeletonValues3D::toContract(const math::Transform3D& transform) noexcept {
    return {.position = transform.position, .rotation = transform.rotation, .scale = transform.scale};
}

Skeleton3DClient::Bone SkeletonValues3D::toContract(const Skeleton3D::Bone& bone) noexcept {
    return {.name = bone.name, .parent = bone.parent ? static_cast<std::int64_t>(*bone.parent) : -1, .rest = toContract(bone.rest)};
}

math::Transform3D SkeletonValues3D::fromContract(const Skeleton3DClient::Transform& transform) noexcept {
    return {.position = transform.position, .rotation = transform.rotation, .scale = transform.scale};
}

} // namespace haylen::animation3d
