#pragma once

#include <lua.hpp>

#include <array>
#include <optional>
#include <string_view>

#include "haylen/2d/lighting/Light2D.hpp"
#include "haylen/core/EnumNames.hpp"
#include "haylen/lua/Type.hpp"

namespace haylen::lua {

template <> struct Type<haylen::lighting2d::Light2D> {
    static constexpr const char* kName = "haylen.Light2D";
    using Storage = haylen::lighting2d::Light2D;
};

} // namespace haylen::lua

namespace haylen::lua::lighting2d {

// Installs the `Light2D` class of `haylen.lighting2d`, whose properties write straight into the light that `graphics2d.drawLight` draws.
class Light2DBinding final {
  public:
    static void install(lua_State* L);

    // Reads a `Light2D`, or a table with its properties over the defaults, at index.
    [[nodiscard]] static haylen::lighting2d::Light2D read(lua_State* L, int index);

    // Creates a light with `newLight({type = 'spot', x = 10, y = 20, radius = 200, ...})`.
    static int newLight(lua_State* L);

    // Returns the light map value at `x` and `y` with `illuminate(ambient, lights, x, y, {lightMask, layer, occluders})`.
    static int illuminate(lua_State* L);

    // Returns the light map value that the `light2d` components of a tree of 2D nodes leave at `x` and `y` with `illuminateNodes(ambient, tree, x, y, {lightMask, layer, shadows})`.
    static int illuminateNodes(lua_State* L);

    // Returns the radial falloff of lights without a texture with `falloff(distance)`, for a distance given as a fraction of the radius.
    static int falloff(lua_State* L);

  private:
    static constexpr std::array<std::string_view, 24> kFields{"type", "x", "y", "radius", "color", "intensity", "rotation", "scaleX", "scaleY", "texture", "innerConeAngle", "outerConeAngle", "height", "visible", "blend", "itemMask", "layerMin", "layerMax", "castsShadows", "shadowFilter", "shadowColor", "shadowSmoothness", "shadowMask", "position"};
    static constexpr std::array<std::string_view, 1> kApplyFields{"shadowed"};
    static constexpr std::array<std::string_view, 3> kIlluminateFields{"lightMask", "layer", "occluders"};
    static constexpr std::array<std::string_view, 3> kIlluminateNodesFields{"lightMask", "layer", "shadows"};

    static int getTexture(lua_State* L);
    static int setTexture(lua_State* L);
    static int affects(lua_State* L);
    static int strengthAt(lua_State* L);
    static int apply(lua_State* L);
    static int shadowedAt(lua_State* L);
};

} // namespace haylen::lua::lighting2d
