#pragma once

#include <array>
#include <optional>
#include <string_view>
#include <vector>

#include "haylen/2d/graphics/Stroke2D.hpp"
#include "haylen/core/EnumNames.hpp"
#include "haylen/math/Color.hpp"
#include "haylen/math/Vec2.hpp"

struct lua_State;

namespace haylen::lua::graphics2d {

// The function `graphics2d.drawStroke(points, options)`, whose points, widths and dashes come from flat lists of numbers or float buffers.
class Stroke2DBinding final {
  public:
    static int drawStroke(lua_State* L);

    // Reads pairs of the numbers of a list or a float buffer at the index as points.
    static void readPoints(lua_State* L, int index, std::vector<haylen::math::Vec2>& target);

  private:
    static constexpr std::array<std::string_view, 14> kFields{"count", "width", "widths", "color", "colors", "join", "cap", "miterLimit", "closed", "texture", "textureMode", "textureLength", "dashes", "dashOffset"};

    // Kept from draw to draw on the frame thread, so a stroke drawn every frame allocates nothing once they have grown.
    inline static std::vector<haylen::math::Vec2> points;
    inline static std::vector<float> numbers;
    inline static std::vector<float> widths;
    inline static std::vector<haylen::math::Color> colors;
    inline static std::vector<float> dashes;
};

} // namespace haylen::lua::graphics2d
