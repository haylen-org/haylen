#pragma once

#include <cstdint>
#include <vector>

#include "haylen/3d/spatial/SpatialRayHit3D.hpp"
#include "haylen/math/Box3D.hpp"
#include "haylen/math/Frustum3D.hpp"
#include "haylen/math/Sphere3D.hpp"
#include "haylen/spatial/AabbTree.hpp"

namespace haylen::spatial3d {

// The dynamic tree of `spatial::AabbTree` over the boxes of 3D entries, which suits many moving entries of any size over unbounded space.
class AabbTree3D final : public spatial::AabbTree<math::Box3D, SpatialRayHit3D> {
  public:
    // The margin enlarges the box the tree keeps for each entry on every side, in meters.
    explicit AabbTree3D(float boundsMargin = 0.1F);

    // Fills `ids` with the entries whose bounds the sphere touches.
    void querySphere(const math::Sphere3D& sphere, std::vector<std::uint64_t>& ids) const;

    // Fills `ids` with the entries whose bounds the frustum does not classify as outside. A branch whose box lies wholly inside the frustum joins without a test, so nothing the camera sees is left out.
    void queryFrustum(const math::Frustum3D& frustum, std::vector<std::uint64_t>& ids) const;
};

} // namespace haylen::spatial3d

namespace haylen::spatial {

extern template class AabbTree<math::Box3D, spatial3d::SpatialRayHit3D>;

} // namespace haylen::spatial
