#pragma once

#include <span>
#include <vector>

#include "haylen/math/Rect2D.hpp"
#include "haylen/math/Segment2D.hpp"
#include "haylen/math/Vec2.hpp"

namespace haylen::spatial2d {

// Computes the area visible from a point among wall segments, the shape of 2D lights and lines of sight. It keeps its buffers between calls, so computing a polygon every frame allocates nothing once the buffers have grown.
class VisibilityPolygon2D final {
  public:
    // Returns the outline of the area visible from the origin, clipped to the bounds, as points in order of increasing angle from -pi. A wall that the origin lies on hides nothing, so a light that crosses a wall never goes out. The points stay valid until the next call. Throws `std::invalid_argument` when a wall or the bounds are not finite or the origin lies outside the bounds.
    const std::vector<math::Vec2>& compute(math::Vec2 origin, std::span<const math::Segment2D> walls, const math::Rect2D& bounds);

  private:
    // Rays pass this far on each side of every wall corner, so they reach past corners that do not block them.
    static constexpr float kCornerAngle = 1e-4F;

    [[nodiscard]] static bool isFinite(math::Vec2 point) noexcept;

    // Tells whether the point lies on the wall, where every ray from it would end at once.
    [[nodiscard]] static bool holds(const math::Segment2D& wall, math::Vec2 point) noexcept;

    std::vector<math::Segment2D> segments;
    std::vector<float> angles;
    std::vector<math::Vec2> points;
};

} // namespace haylen::spatial2d
