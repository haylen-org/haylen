#pragma once

#include "haylen/3d/graphics/LightProfile3D.hpp"
#include "haylen/lua/Userdata.hpp"

struct lua_State;

namespace haylen::lua {

template <> struct Type<haylen::graphics3d::LightProfile3D> {
    static constexpr const char* kName = "haylen.LightProfile3D";
    using Storage = haylen::graphics3d::LightProfile3D;
};

} // namespace haylen::lua

namespace haylen::lua::graphics3d {

// Installs the `LightProfile3D` class of `haylen.graphics3d`, the distribution of the light of a point light that an IES file describes, which the assets of the type `lightProfile3d` and `graphics3d.newLightProfile` make.
class LightProfile3DBinding final {
  public:
    static void install(lua_State* L);

    // Reads a profile from the text of an IES file with `newLightProfile(text, name)`, whose name the errors give.
    static int create(lua_State* L);

    // Pushes a profile that an asset holds.
    static void push(lua_State* L, const haylen::graphics3d::LightProfile3D& profile);

  private:
    static int getPeakIntensity(lua_State* L);

    // The share of the peak intensity along a direction with `profile:sample(vertical, horizontal)`, its angles in radians.
    static int sample(lua_State* L);
};

} // namespace haylen::lua::graphics3d
