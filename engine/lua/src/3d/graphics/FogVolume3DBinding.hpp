#pragma once

#include <array>
#include <string_view>

#include "haylen/3d/graphics/FogVolumeInstance3D.hpp"
#include "haylen/3d/lighting/FogVolume3D.hpp"
#include "haylen/lua/Type.hpp"

struct lua_State;

namespace haylen::lua {

template <> struct Type<haylen::graphics3d::FogVolumeInstance3D> {
    static constexpr const char* kName = "haylen.FogVolumeInstance3D";
    using Storage = haylen::graphics3d::FogVolumeInstance3D;
};

} // namespace haylen::lua

namespace haylen::lua::graphics3d {

// Installs the `FogVolumeInstance3D` class of `haylen.graphics3d` and holds the functions of a render world that add and remove its volumes of fog. A volume keeps its world alive, its properties read and write the world, and a world takes only its own volumes.
class FogVolume3DBinding final {
  public:
    static void install(lua_State* L);

    static int addFogVolume(lua_State* L);
    static int removeFogVolume(lua_State* L);
    static int getFogVolumeCount(lua_State* L);

    // Gives a `fogVolume3d` component of a 3D node the volume of a table of options with `graphics3d.setFogVolume(component, options)`, whose position and rotation come from the node.
    static int setFogVolume(lua_State* L);

  private:
    static constexpr std::array<std::string_view, 17> kFields{"shape", "position", "rotation", "size", "density", "fadeDistance", "color", "intensity", "environment", "scattering", "tint", "anisotropy", "noise", "noiseSize", "noiseVelocity", "layers", "visible"};

    [[nodiscard]] static haylen::lighting3d::FogVolume3D readOptions(lua_State* L, int index);

    template <auto Field> static int getField(lua_State* L);
    template <auto Field> static int setField(lua_State* L);
    static int getValid(lua_State* L);
    static int equal(lua_State* L);
};

} // namespace haylen::lua::graphics3d
