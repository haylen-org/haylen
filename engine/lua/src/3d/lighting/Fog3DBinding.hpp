#pragma once

#include <array>
#include <string_view>

#include "haylen/3d/lighting/Fog3D.hpp"
#include "haylen/lua/Userdata.hpp"

struct lua_State;

namespace haylen::lua {

template <> struct Type<haylen::lighting3d::Fog3D> {
    static constexpr const char* kName = "haylen.Fog3D";
    using Storage = haylen::lighting3d::Fog3D;
};

} // namespace haylen::lua

namespace haylen::lua::lighting3d {

// Installs the `Fog3D` class, whose properties are its options, and every handle of one fog sees what another one sets.
class Fog3DBinding final {
  public:
    static void install(lua_State* L);

    // Creates a fog with `newFog([options])`, whose options are the properties of a fog.
    static int create(lua_State* L);

  private:
    static constexpr std::array<std::string_view, 15> kFields{"falloff", "color", "intensity", "environment", "density", "height", "heightFalloff", "startDistance", "endDistance", "maxOpacity", "backgroundOpacity", "scattering", "anisotropy", "volumetric", "volumetricDistance"};

    template <auto Field> static int getOption(lua_State* L);
    template <auto Field> static int setOption(lua_State* L);
};

} // namespace haylen::lua::lighting3d
