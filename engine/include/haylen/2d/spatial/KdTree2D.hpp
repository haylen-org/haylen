#pragma once

#include <cstdint>
#include <optional>
#include <vector>

#include "haylen/2d/spatial/SpatialRayHit2D.hpp"
#include "haylen/math/Circle2D.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/spatial/KdTree.hpp"

namespace haylen::spatial2d {

// The k-d tree of `spatial::KdTree` over 2D points, whose radius makes each entry a circle, which suits points that rarely change when nearest queries come most often.
class KdTree2D final : public spatial::KdTree<math::Rect2D, SpatialRayHit2D> {
  public:
    [[nodiscard]] std::optional<math::Circle2D> getCircle(std::uint64_t id) const;

    // Fills `ids` with the entries whose circles touch the circle.
    void queryCircle(const math::Circle2D& circle, std::vector<std::uint64_t>& ids) const;
};

} // namespace haylen::spatial2d

namespace haylen::spatial {

extern template class KdTree<math::Rect2D, spatial2d::SpatialRayHit2D>;

} // namespace haylen::spatial
