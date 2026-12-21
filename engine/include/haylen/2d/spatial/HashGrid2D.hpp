#pragma once

#include <cstdint>
#include <vector>

#include "haylen/2d/spatial/SpatialRayHit2D.hpp"
#include "haylen/math/Circle2D.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/spatial/HashGrid.hpp"

namespace haylen::spatial2d {

// The spatial hash of `spatial::HashGrid` over the rectangles of 2D entries, which suits many entries of similar size that move every frame.
class HashGrid2D final : public spatial::HashGrid<math::Rect2D, SpatialRayHit2D> {
  public:
    // The cell size is the edge of every square cell, in the units of the world.
    explicit HashGrid2D(float gridCellSize);

    // Fills `ids` with the entries whose bounds the circle touches.
    void queryCircle(const math::Circle2D& circle, std::vector<std::uint64_t>& ids) const;
};

} // namespace haylen::spatial2d

namespace haylen::spatial {

extern template class HashGrid<math::Rect2D, spatial2d::SpatialRayHit2D>;

} // namespace haylen::spatial
