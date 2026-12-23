#pragma once

#include <array>
#include <string_view>

#include "haylen/3d/graphics/TextPath3D.hpp"
#include "haylen/lua/Type.hpp"
#include "haylen/math/Vec3.hpp"

struct lua_State;

namespace haylen::lua {

template <> struct Type<haylen::graphics3d::TextPath3D> {
    static constexpr const char* kName = "haylen.TextPath3D";
    using Storage = haylen::graphics3d::TextPath3D;
};

} // namespace haylen::lua

namespace haylen::lua::graphics3d {

// Installs the `TextPath3D` class of `haylen.graphics3d`, the curve that a `Text3D` follows.
class TextPath3DBinding final {
  public:
    static void install(lua_State* L);

    // Makes a text path with `graphics3d.newTextPath(curve, options)` from a `Spline3D`, a `CurvePath3D` or a `ParametricCurve3D`, whose options take the `up` that its normals turn toward and the `alignment`, `offset` and `distance` of the path.
    static int create(lua_State* L);

  private:
    static constexpr std::array<std::string_view, 4> kFields{"up", "alignment", "offset", "distance"};

    [[nodiscard]] static haylen::graphics3d::TextPath3D readCurve(lua_State* L, int index, haylen::math::Vec3 up);
    static int frame(lua_State* L);
};

} // namespace haylen::lua::graphics3d
