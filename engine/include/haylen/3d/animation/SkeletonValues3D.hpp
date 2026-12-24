#pragma once

#include "haylen/3d/animation/Skeleton3D.hpp"
#include "haylen/3d/animation/Skeleton3DClient.hpp"
#include "haylen/math/Transform3D.hpp"

namespace haylen::animation3d {

// Converts the transforms and the bones of skeletons between C++ and the structs of the plugin contract, for the services and the plugins that hand them over.
class SkeletonValues3D final {
  public:
    [[nodiscard]] static Skeleton3DClient::Transform toContract(const math::Transform3D& transform) noexcept;

    // The name of the bone lives as long as the bone, and a bone without a parent has the parent -1.
    [[nodiscard]] static Skeleton3DClient::Bone toContract(const Skeleton3D::Bone& bone) noexcept;

    [[nodiscard]] static math::Transform3D fromContract(const Skeleton3DClient::Transform& transform) noexcept;
};

} // namespace haylen::animation3d
