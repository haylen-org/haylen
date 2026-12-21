#pragma once

#include <lua.hpp>

#include <optional>

#include "haylen/math/Ray2D.hpp"
#include "haylen/math/RayHit2D.hpp"
#include "haylen/math/Vec2.hpp"

namespace haylen::lua::math {

// Adds the `Ray2D` class and the ray casts of `math::Raycast2D` to `haylen.math`. Hits cross into Lua as `{point, normal, distance, fraction}` tables, the fields of the hits of 2D physics.
class Raycast2DBinding final {
  public:
    static void install(lua_State* L);

    // Sets the functions that make rays and cast them on the module table at the top of the stack.
    static void addFunctions(lua_State* L);

    // Pushes a hit table for a ray of the given length. The fraction is the distance over that length, or zero for rays without an end.
    static void pushHit(lua_State* L, const haylen::math::RayHit2D& hit, float length);

    // Sets the 1-based index field of the hit table on top of the stack.
    static void setIndex(lua_State* L, const haylen::math::RayHit2D& hit);

  private:
    // Pushes `nil` when there is no hit, and otherwise the hit with its index when the cast targets a list.
    static void pushResult(lua_State* L, const std::optional<haylen::math::RayHit2D>& hit, float length, bool indexed);

    // A ray keeps a direction of length one, so its hits measure distances.
    static void checkDirection(haylen::math::Vec2 direction);
    [[nodiscard]] static haylen::math::Ray2D newRay(haylen::math::Vec2 origin, haylen::math::Vec2 direction, std::optional<float> length);

    static int raycastSegment(lua_State* L);
    static int raycastRect(lua_State* L);
    static int raycastCircle(lua_State* L);
    static int raycastPolygon(lua_State* L);
    static int raycastChain(lua_State* L);
    static int raycastSegments(lua_State* L);
    static int raycastSegmentsAll(lua_State* L);
    static int bounceRay(lua_State* L);
    static int rayFan(lua_State* L);
};

} // namespace haylen::lua::math
