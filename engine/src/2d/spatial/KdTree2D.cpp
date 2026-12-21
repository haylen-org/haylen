#include "haylen/2d/spatial/KdTree2D.hpp"

namespace haylen::spatial {

template class KdTree<math::Rect2D, spatial2d::SpatialRayHit2D>;

} // namespace haylen::spatial

namespace haylen::spatial2d {

std::optional<math::Circle2D> KdTree2D::getCircle(std::uint64_t id) const {
    return getBall(id);
}

void KdTree2D::queryCircle(const math::Circle2D& circle, std::vector<std::uint64_t>& ids) const {
    queryBall(circle, ids);
}

} // namespace haylen::spatial2d
