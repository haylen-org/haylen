#include "haylen/2d/spatial/AabbTree2D.hpp"

namespace haylen::spatial {

template class AabbTree<math::Rect2D, spatial2d::SpatialRayHit2D>;

} // namespace haylen::spatial

namespace haylen::spatial2d {

AabbTree2D::AabbTree2D(float boundsMargin) : spatial::AabbTree<math::Rect2D, SpatialRayHit2D>(boundsMargin) {}

void AabbTree2D::queryCircle(const math::Circle2D& circle, std::vector<std::uint64_t>& ids) const {
    queryBall(circle, ids);
}

} // namespace haylen::spatial2d
