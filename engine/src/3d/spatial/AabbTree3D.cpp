#include "haylen/3d/spatial/AabbTree3D.hpp"

namespace haylen::spatial {

template class AabbTree<math::Box3D, spatial3d::SpatialRayHit3D>;

} // namespace haylen::spatial

namespace haylen::spatial3d {

AabbTree3D::AabbTree3D(float boundsMargin) : spatial::AabbTree<math::Box3D, SpatialRayHit3D>(boundsMargin) {}

void AabbTree3D::querySphere(const math::Sphere3D& sphere, std::vector<std::uint64_t>& ids) const {
    queryBall(sphere, ids);
}

void AabbTree3D::queryFrustum(const math::Frustum3D& frustum, std::vector<std::uint64_t>& ids) const {
    queryRegion(frustum, ids);
}

} // namespace haylen::spatial3d
