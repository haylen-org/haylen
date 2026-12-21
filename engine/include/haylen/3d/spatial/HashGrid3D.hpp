#pragma once

#include <cstdint>
#include <vector>

#include "haylen/3d/spatial/SpatialRayHit3D.hpp"
#include "haylen/math/Box3D.hpp"
#include "haylen/math/Frustum3D.hpp"
#include "haylen/math/Sphere3D.hpp"
#include "haylen/spatial/HashGrid.hpp"

namespace haylen::spatial3d {

// The spatial hash of `spatial::HashGrid` over the boxes of 3D entries, which suits many entries of similar size that move every frame.
class HashGrid3D final : public spatial::HashGrid<math::Box3D, SpatialRayHit3D> {
  public:
    // The cell size is the edge of every cubic cell, in meters.
    explicit HashGrid3D(float gridCellSize);

    // Fills `ids` with the entries whose bounds the sphere touches.
    void querySphere(const math::Sphere3D& sphere, std::vector<std::uint64_t>& ids) const;

    // Fills `ids` with the entries whose bounds the frustum does not classify as outside, testing each entry once, since a frustum reaches across far more cells than its entries fill.
    void queryFrustum(const math::Frustum3D& frustum, std::vector<std::uint64_t>& ids) const;
};

} // namespace haylen::spatial3d

namespace haylen::spatial {

extern template class HashGrid<math::Box3D, spatial3d::SpatialRayHit3D>;

} // namespace haylen::spatial
