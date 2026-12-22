#pragma once

#include <array>
#include <memory>
#include <string_view>

#include "haylen/lua/Type.hpp"
#include "haylen/xr/Session.hpp"

struct lua_State;

namespace haylen::lua {

template <> struct Type<haylen::xr::Session> {
    static constexpr const char* kName = "haylen.XrSession";
    using Storage = std::shared_ptr<haylen::xr::Session>;
};

} // namespace haylen::lua

namespace haylen::lua::xr {

// Installs the `XrSession` class of `haylen.xr`, a session of XR that `xr.requestSessionAsync` answers, with its state, the views of the frame that the app updates, the spaces it locates and the bounds of the area that the person walks in.
class SessionBinding final {
  public:
    static void install(lua_State* L);

    // Sets the `position` and the `orientation` of a pose on the table at the top of the stack.
    static void pushPose(lua_State* L, const haylen::xr::Session::Pose& pose);

  private:
    static constexpr std::array<std::string_view, 1> kOwnerOptions{"owner"};

    static void pushLocation(lua_State* L, const haylen::xr::Session::Location& location);

    static int mode(lua_State* L);
    static int space(lua_State* L);
    static int state(lua_State* L);
    static int runtime(lua_State* L);
    static int running(lua_State* L);
    static int displayTime(lua_State* L);
    static int shown(lua_State* L);
    static int views(lua_State* L);
    static int frameRate(lua_State* L);
    static int frameRates(lua_State* L);
    static int locate(lua_State* L);
    static int viewer(lua_State* L);
    static int bounds(lua_State* L);
    static int boundsDistance(lua_State* L);
    static int inputSources(lua_State* L);
    static int requestFrameRate(lua_State* L);
    static int requestViewScale(lua_State* L);
    static int foveation(lua_State* L);
    static int setFoveation(lua_State* L);
    static int stats(lua_State* L);
    static int addLayer(lua_State* L);
    static int layers(lua_State* L);
    static int close(lua_State* L);
};

} // namespace haylen::lua::xr
