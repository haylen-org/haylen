#pragma once

#include <lua.hpp>

#include <array>
#include <optional>
#include <string_view>

#include "haylen/math/Ray2D.hpp"
#include "haylen/math/RayHit2D.hpp"
#include "haylen/math/Vec2.hpp"

namespace haylen::lua::math {

// Adds the `Ray2D` class and the ray casts of `math::Raycast2D` to `haylen.math`. Hits cross into Lua as `{point, normal, distance, fraction}` tables, the fields of the hits of 2D physics.
class Raycast2DBinding final {
  public:
    static void install(lua_State* L);

    // Sets the functions that make rays on the module table at the top of the stack.
    static void addFunctions(lua_State* L);

    // Pushes a hit table for a ray of the given length. The fraction is the distance over that length, or zero for rays without an end.
    static void pushHit(lua_State* L, const haylen::math::RayHit2D& hit, float length);

    // Sets the 1-based index field of the hit table on top of the stack.
    static void setIndex(lua_State* L, const haylen::math::RayHit2D& hit);

  private:
    static constexpr std::array<std::string_view, 1> kChainFields{"closed"};
    static constexpr std::array<std::string_view, 1> kSegmentsFields{"limit"};

    // Pushes `nil` when there is no hit, and otherwise the hit with its index when the cast targets a list.
    static void pushResult(lua_State* L, const std::optional<haylen::math::RayHit2D>& hit, float length, bool indexed);

    // A ray keeps a direction of length one, so its hits measure distances.
    static void checkDirection(haylen::math::Vec2 direction);
    [[nodiscard]] static haylen::math::Ray2D newRay(haylen::math::Vec2 origin, haylen::math::Vec2 direction, std::optional<float> length);

    [[nodiscard]] static const haylen::math::Ray2D& check(lua_State* L);
    static int cast(lua_State* L);
    static int castPolygon(lua_State* L);
    static int castChain(lua_State* L);
    static int castSegments(lua_State* L);
    static int castSegmentsAll(lua_State* L);
    static int castFan(lua_State* L);
    static int bounce(lua_State* L);
};

} // namespace haylen::lua::math
