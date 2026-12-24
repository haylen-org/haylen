#pragma once

#include "haylen/3d/lighting/LightHarmonics3D.hpp"
#include "haylen/lua/Userdata.hpp"

struct lua_State;

namespace haylen::lua {

template <> struct Type<haylen::lighting3d::LightHarmonics3D> {
    static constexpr const char* kName = "haylen.LightHarmonics3D";
    using Storage = haylen::lighting3d::LightHarmonics3D;
};

} // namespace haylen::lua

namespace haylen::lua::lighting3d {

// Installs the `LightHarmonics3D` class of `haylen.lighting3d`, the light that reaches a point from every side, which `lighting3d.newLightHarmonics` makes and which light probes hold.
class LightHarmonics3DBinding final {
  public:
    static void install(lua_State* L);

    // Makes harmonics without light with `newLightHarmonics()`, or with the nine colors of a list as `Vec3` values.
    static int create(lua_State* L);

  private:
    static int getColors(lua_State* L);

    // Adds light with `harmonics:addLight(direction, radiance, solidAngle)` and the light of others with `harmonics:add(other, [share])`.
    static int addLight(lua_State* L);
    static int add(lua_State* L);

    // The light of a surface that faces a direction with `harmonics:illuminance(normal)`.
    static int getIlluminance(lua_State* L);
    static int getRotated(lua_State* L);
    static int equal(lua_State* L);
};

} // namespace haylen::lua::lighting3d
