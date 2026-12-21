#pragma once

#include <cstdint>
#include <vector>

#include "haylen/2d/spatial/SpatialRayHit2D.hpp"
#include "haylen/math/Circle2D.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/spatial/AabbTree.hpp"

namespace haylen::spatial2d {

// The dynamic tree of `spatial::AabbTree` over the rectangles of 2D entries, which suits many moving entries of any size over unbounded space.
class AabbTree2D final : public spatial::AabbTree<math::Rect2D, SpatialRayHit2D> {
  public:
    // The margin enlarges the box the tree keeps for each entry on every side, in the units of the world.
    explicit AabbTree2D(float boundsMargin = 4.0F);

    // Fills `ids` with the entries whose bounds the circle touches.
    void queryCircle(const math::Circle2D& circle, std::vector<std::uint64_t>& ids) const;
};

} // namespace haylen::spatial2d

namespace haylen::spatial {

extern template class AabbTree<math::Rect2D, spatial2d::SpatialRayHit2D>;

} // namespace haylen::spatial
