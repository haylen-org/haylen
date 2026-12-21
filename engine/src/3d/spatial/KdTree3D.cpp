#include "haylen/3d/spatial/KdTree3D.hpp"

namespace haylen::spatial {

template class KdTree<math::Box3D, spatial3d::SpatialRayHit3D>;

} // namespace haylen::spatial

namespace haylen::spatial3d {

std::optional<math::Sphere3D> KdTree3D::getSphere(std::uint64_t id) const {
    return getBall(id);
}

void KdTree3D::querySphere(const math::Sphere3D& sphere, std::vector<std::uint64_t>& ids) const {
    queryBall(sphere, ids);
}

void KdTree3D::queryFrustum(const math::Frustum3D& frustum, std::vector<std::uint64_t>& ids) const {
    queryRegion(frustum, ids);
}

} // namespace haylen::spatial3d
