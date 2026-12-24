#pragma once

#include <array>
#include <string_view>

struct lua_State;

namespace haylen::graphics2d {
struct Glass2D;
}

namespace haylen::lua::graphics2d {
// The function of `haylen.graphics2d` that draws glass over what lies behind it.
class Glass2DBinding final {
  public:
    // Draws glass with `drawGlass(rect, {blur, saturation, brightness, filter, tint, rim, rimWidth, refraction, kind, polygon, radius, rotation, ..., layer, material, ...})`, whose options join those of the glass, those of the shape of `drawShape` without a texture and the draw order. The color functions of `filter` grade the image behind after the saturation and the brightness, and a blur of the filter takes the place of `blur`, which is a radius or the table of a radius that changes over the glass.
    static int drawGlass(lua_State* L);

  private:
    static constexpr std::array<std::string_view, 18> kGlassFields{"blur", "saturation", "brightness", "filter", "tint", "rim", "rimWidth", "refraction", "kind", "polygon", "radius", "rotation", "startAngle", "sweep", "color", "borderWidth", "borderColor", "softness"};

    static void readGlassField(lua_State* L, std::string_view key, haylen::graphics2d::Glass2D& glass);
};

} // namespace haylen::lua::graphics2d
