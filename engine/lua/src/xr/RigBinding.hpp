#pragma once

#include <array>
#include <string_view>

#include "haylen/lua/Type.hpp"
#include "haylen/xr/Rig.hpp"

struct lua_State;

namespace haylen::lua {

template <> struct Type<haylen::xr::Rig> {
    static constexpr const char* kName = "haylen.XrRig";
    using Storage = haylen::xr::Rig;
};

} // namespace haylen::lua

namespace haylen::lua::xr {

// Installs the `XrRig` class of `haylen.xr`, which carries the space of an XR session through the world with turns, moves, teleports, recentering, the calibration of the height and the vignette of comfort.
class RigBinding final {
  public:
    static void install(lua_State* L);

    // Creates a rig with `xr.newRig([options])`, under reduced motion when the system asks for it unless the options say otherwise.
    static int create(lua_State* L);

  private:
    static constexpr std::array<std::string_view, 7> kFields{"turning", "snapAngle", "turnSpeed", "moveSpeed", "eyeHeight", "vignetteStrength", "reducedMotion"};

    template <float haylen::xr::Rig::Options::* Field> static int getOption(lua_State* L);
    template <float haylen::xr::Rig::Options::* Field> static int setOption(lua_State* L);

    static int turning(lua_State* L);
    static int setTurning(lua_State* L);
    static int position(lua_State* L);
    static int setPosition(lua_State* L);
    static int yaw(lua_State* L);
    static int setYaw(lua_State* L);
    static int heightOffset(lua_State* L);
    static int setHeightOffset(lua_State* L);
    static int reducedMotion(lua_State* L);
    static int setReducedMotion(lua_State* L);
    static int origin(lua_State* L);
    static int rotation(lua_State* L);
    static int vignette(lua_State* L);
    static int viewer(lua_State* L);
    static int toWorld(lua_State* L);
    static int turn(lua_State* L);
    static int updateTurn(lua_State* L);
    static int move(lua_State* L);
    static int teleport(lua_State* L);
    static int recenter(lua_State* L);
    static int calibrateHeight(lua_State* L);
    static int update(lua_State* L);
};

} // namespace haylen::lua::xr
