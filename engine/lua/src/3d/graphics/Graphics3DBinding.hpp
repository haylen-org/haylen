#pragma once

#include <array>
#include <string_view>

#include "haylen/3d/graphics/Renderer3D.hpp"

struct lua_State;

namespace haylen::lua::graphics3d {

// Installs `haylen.graphics3d` with its cameras, meshes, materials and render worlds, and draws worlds through cameras with `render`.
class Graphics3DBinding final {
  public:
    static void install(lua_State* L);

  private:
    static constexpr std::array<std::string_view, 1> kViewFields{"order"};

    static int open(lua_State* L);

    // Draws a world through a camera into a view of the frame with `render(world, camera, {order})`.
    static int render(lua_State* L);
    [[nodiscard]] static haylen::graphics3d::Renderer3D::ViewOptions readViewOptions(lua_State* L, int index);
};

} // namespace haylen::lua::graphics3d
