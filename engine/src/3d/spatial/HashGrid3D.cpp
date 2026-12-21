#include "haylen/3d/spatial/HashGrid3D.hpp"

namespace haylen::spatial {

template class HashGrid<math::Box3D, spatial3d::SpatialRayHit3D>;

} // namespace haylen::spatial

namespace haylen::spatial3d {

HashGrid3D::HashGrid3D(float gridCellSize) : spatial::HashGrid<math::Box3D, SpatialRayHit3D>(gridCellSize) {}

void HashGrid3D::querySphere(const math::Sphere3D& sphere, std::vector<std::uint64_t>& ids) const {
    queryBall(sphere, ids);
}

void HashGrid3D::queryFrustum(const math::Frustum3D& frustum, std::vector<std::uint64_t>& ids) const {
    queryRegion(frustum, ids);
}

} // namespace haylen::spatial3d
