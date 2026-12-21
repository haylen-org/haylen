#include "haylen/2d/spatial/HashGrid2D.hpp"

namespace haylen::spatial {

template class HashGrid<math::Rect2D, spatial2d::SpatialRayHit2D>;

} // namespace haylen::spatial

namespace haylen::spatial2d {

HashGrid2D::HashGrid2D(float gridCellSize) : spatial::HashGrid<math::Rect2D, SpatialRayHit2D>(gridCellSize) {}

void HashGrid2D::queryCircle(const math::Circle2D& circle, std::vector<std::uint64_t>& ids) const {
    queryBall(circle, ids);
}

} // namespace haylen::spatial2d
