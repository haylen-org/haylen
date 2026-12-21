#pragma once

#include <cstdint>
#include <optional>
#include <vector>

#include "haylen/3d/spatial/SpatialRayHit3D.hpp"
#include "haylen/math/Box3D.hpp"
#include "haylen/math/Frustum3D.hpp"
#include "haylen/math/Sphere3D.hpp"
#include "haylen/spatial/KdTree.hpp"

namespace haylen::spatial3d {

// The k-d tree of `spatial::KdTree` over 3D points, whose radius makes each entry a sphere, which suits points that rarely change when nearest queries come most often.
class KdTree3D final : public spatial::KdTree<math::Box3D, SpatialRayHit3D> {
  public:
    [[nodiscard]] std::optional<math::Sphere3D> getSphere(std::uint64_t id) const;

    // Fills `ids` with the entries whose spheres touch the sphere.
    void querySphere(const math::Sphere3D& sphere, std::vector<std::uint64_t>& ids) const;

    // Fills `ids` with the entries whose spheres the frustum does not classify as outside. A part of the tree whose region lies wholly inside the frustum joins without a test.
    void queryFrustum(const math::Frustum3D& frustum, std::vector<std::uint64_t>& ids) const;
};

} // namespace haylen::spatial3d

namespace haylen::spatial {

extern template class KdTree<math::Box3D, spatial3d::SpatialRayHit3D>;

} // namespace haylen::spatial
