#pragma once

#include <lua.hpp>

#include <optional>
#include <vector>

#include "haylen/math/Circle2D.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/math/Segment2D.hpp"
#include "haylen/math/Vec2.hpp"

namespace haylen::lua::math {

// Installs the circles and the segments of 2D of `haylen.math` with the makers of rectangles that name what they make.
class Geometry2DBinding final {
  public:
    static void install(lua_State* L);

    // Sets `circle2d`, `segment2d`, `rect2dFromMinMax`, `rect2dFromCenter` and `rect2dBounds` on the module table at the top of the stack.
    static void addFunctions(lua_State* L);

  private:
    static void checkRadius(float radius);
    [[nodiscard]] static haylen::math::Circle2D newCircle(haylen::math::Vec2 center, float radius);
    [[nodiscard]] static haylen::math::Segment2D newSegment(haylen::math::Vec2 start, haylen::math::Vec2 end);
    [[nodiscard]] static haylen::math::Rect2D pointBounds(std::vector<haylen::math::Vec2> points);
    [[nodiscard]] static float segmentLength(const haylen::math::Segment2D& self);
    [[nodiscard]] static haylen::math::Vec2 segmentClosestPoint(const haylen::math::Segment2D& self, haylen::math::Vec2 point);
    [[nodiscard]] static float segmentDistance(const haylen::math::Segment2D& self, haylen::math::Vec2 point);
    [[nodiscard]] static std::optional<haylen::math::Vec2> segmentIntersection(const haylen::math::Segment2D& self, haylen::math::Segment2D other);

    static int circleIntersects(lua_State* L);
};

} // namespace haylen::lua::math
