#pragma once

#include <lua.hpp>

#include <array>
#include <cstdint>
#include <string_view>
#include <vector>

#include "haylen/math/Vec2.hpp"

namespace haylen::lua::math {

// Adds the `polygon` and `marchingSquares` tables of `haylen.math`. Shapes cross into Lua as lists of outlines, each a list of points, and a single outline also works wherever a shape does.
class Polygon2DBinding final {
  public:
    // Sets the tables on the module table at the top of the stack.
    static void addFunctions(lua_State* L);

    // Reads a shape, or one outline as a shape with one outline.
    [[nodiscard]] static std::vector<std::vector<haylen::math::Vec2>> readShape(lua_State* L, int index);

    // Reads a shape as the points of its outlines one after another and the number of points of each, into storage that the caller keeps, such as the storage of a shape drawn every frame.
    static void readShape(lua_State* L, int index, std::vector<haylen::math::Vec2>& points, std::vector<std::uint32_t>& counts);

  private:
    static constexpr std::array<std::string_view, 2> kOffsetFields{"join", "miterLimit"};
    static constexpr std::array<std::string_view, 4> kStrokeFields{"join", "cap", "miterLimit", "closed"};
    static constexpr std::array<std::string_view, 3> kTraceFields{"threshold", "spacing", "origin"};
    static constexpr std::array<std::string_view, 2> kBitmapFields{"spacing", "origin"};

    [[nodiscard]] static bool isPoint(lua_State* L, int index);
    static void appendOutline(lua_State* L, int index, std::vector<haylen::math::Vec2>& points);
    [[nodiscard]] static std::vector<std::vector<haylen::math::Vec2>> readClips(lua_State* L, int index);

    static int unite(lua_State* L);
    static int subtract(lua_State* L);
    static int intersect(lua_State* L);
    static int exclude(lua_State* L);
    static int offset(lua_State* L);
    static int stroke(lua_State* L);
    static int resolve(lua_State* L);
    static int simplify(lua_State* L);
    static int decompose(lua_State* L);
    static int area(lua_State* L);
    static int trace(lua_State* L);
    static int traceBitmap(lua_State* L);
};

} // namespace haylen::lua::math
