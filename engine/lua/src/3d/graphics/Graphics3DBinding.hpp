#pragma once

#include <array>
#include <string_view>

#include "haylen/3d/graphics/Renderer3D.hpp"

struct lua_State;

namespace haylen::lua::graphics3d {

// Installs `haylen.graphics3d` with its cameras, meshes, materials, render worlds and ambient occlusions, draws worlds through cameras with `render` and offers effects and tone mappings to the views of cameras with `addEffect` and `addToneMapping`.
class Graphics3DBinding final {
  public:
    static void install(lua_State* L);

  private:
    static constexpr std::array<std::string_view, 1> kViewFields{"order"};
    static constexpr std::array<std::string_view, 1> kConnectionFields{"owner"};

    static int open(lua_State* L);

    // Draws a world through a camera into a view of the frame with `render(world, camera, {order})`.
    static int render(lua_State* L);
    [[nodiscard]] static haylen::graphics3d::Renderer3D::ViewOptions readViewOptions(lua_State* L, int index);

    // Offers an effect to the cameras of 3D views under a name with `addEffect(name, effect, {owner})`, which returns the connection that removes it. The effect ends with its owner, and without one it takes the default owner.
    static int addEffect(lua_State* L);

    // Offers a tone mapping to the cameras of 3D views under a name with `addToneMapping(name, shader, {owner})`, which returns the connection that removes it. The tone mapping ends with its owner, and without one it takes the default owner.
    static int addToneMapping(lua_State* L);
    [[nodiscard]] static int pushOwner(lua_State* L, int index);
    [[nodiscard]] static haylen::core::Lifetime getLifetime(lua_State* L, int owner);
    static void pushConnection(lua_State* L, int owner, haylen::core::Connection connection);

    // Returns the format that the views of cameras without a color format draw their light into on this device with `colorFormat()`, `rgba16Float`, or `rgba8Srgb` where the device draws, blends or filters no half floats.
    static int colorFormat(lua_State* L);
};

} // namespace haylen::lua::graphics3d
