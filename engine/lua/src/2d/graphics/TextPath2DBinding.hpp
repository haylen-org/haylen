#pragma once

#include <array>
#include <string_view>
#include <vector>

#include "haylen/2d/graphics/TextPath2D.hpp"
#include "haylen/lua/Type.hpp"
#include "haylen/math/Vec2.hpp"

struct lua_State;

namespace haylen::lua {

template <> struct Type<haylen::graphics2d::TextPath2D> {
    static constexpr const char* kName = "haylen.TextPath2D";
    using Storage = haylen::graphics2d::TextPath2D;
};

} // namespace haylen::lua

namespace haylen::lua::graphics2d {

// Installs the `TextPath2D` class of `haylen.graphics2d`, the line that `drawTextOnPath` and `drawRichTextOnPath` follow.
class TextPath2DBinding final {
  public:
    static void install(lua_State* L);

    // Makes a text path with `graphics2d.newTextPath(points or path or spline, options)`, whose options take `closed` for a list of points, `tolerance` for a path or a spline, and the `alignment`, `offset` and `distance` of the path.
    static int create(lua_State* L);

  private:
    static constexpr std::array<std::string_view, 3> kPlacementFields{"alignment", "offset", "distance"};
    static constexpr std::array<std::string_view, 1> kPointsFields{"closed"};
    static constexpr std::array<std::string_view, 1> kCurveFields{"tolerance"};

    static int frame(lua_State* L);
    static int points(lua_State* L);

    // Kept from call to call on the frame thread.
    inline static std::vector<haylen::math::Vec2> polyline;
};

} // namespace haylen::lua::graphics2d
