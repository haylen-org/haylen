#pragma once

#include <array>
#include <string_view>

#include "haylen/3d/graphics/SvgExport3D.hpp"

struct lua_State;

namespace haylen::lua::graphics3d {

// Draws views of worlds of 3D into SVG images for `haylen.graphics3d`.
class SvgExport3DBinding final {
  public:
    // Resolves with the text of the image, with `encodeSvgAsync(world, camera, {width, height, background, shading, edgeWidth, edgeColor, edgeAngle, owner, cancel})`.
    static int encodeAsync(lua_State* L);

    // Writes the image into the user storage under the path with `writeSvgAsync(world, camera, path, {width, height, background, shading, edgeWidth, edgeColor, edgeAngle, owner, cancel})` and resolves with `true`.
    static int writeAsync(lua_State* L);

  private:
    static constexpr std::array<std::string_view, 7> kFields{"width", "height", "background", "shading", "edgeWidth", "edgeColor", "edgeAngle"};

    [[nodiscard]] static haylen::graphics3d::SvgExport3D readOptions(lua_State* L, int index);
};

} // namespace haylen::lua::graphics3d
