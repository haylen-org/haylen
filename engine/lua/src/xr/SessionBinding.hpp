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

// Installs the `XrSession` class of `haylen.xr`, a session of XR that `xr.requestSessionAsync` answers, with its state, the views of the frame that the app updates, the spaces it locates, the bounds of the area that the person walks in, and the hands, body, face, planes, meshes, anchors, hit tests, camera images, depth and light that its runtime and the extensions of XR track.
class SessionBinding final {
  public:
    static void install(lua_State* L);

    // Sets the `position` and the `orientation` of a pose on the table at the top of the stack.
    static void pushPose(lua_State* L, const haylen::xr::Session::Pose& pose);

  private:
    static constexpr std::array<std::string_view, 1> kOwnerOptions{"owner"};
    static constexpr std::array<std::string_view, 2> kAnchorOptions{"position", "orientation"};
    static constexpr std::array<std::string_view, 4> kHitTestOptions{"space", "origin", "direction", "kinds"};

    static void pushLocation(lua_State* L, const haylen::xr::Session::Location& location);
    static void pushHand(lua_State* L, const haylen::xr::Hand& hand);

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
    static int requestModels(lua_State* L);
    static int models(lua_State* L);
    static int readModelData(lua_State* L);
    static int requestFrameRate(lua_State* L);
    static int requestViewScale(lua_State* L);
    static int foveation(lua_State* L);
    static int setFoveation(lua_State* L);
    static int stats(lua_State* L);
    static int addLayer(lua_State* L);
    static int layers(lua_State* L);
    static int features(lua_State* L);
    static int blendModes(lua_State* L);
    static int blendMode(lua_State* L);
    static int setBlendMode(lua_State* L);
    static int hands(lua_State* L);
    static int body(lua_State* L);
    static int face(lua_State* L);
    static int planes(lua_State* L);
    static int sceneMeshes(lua_State* L);
    static int anchors(lua_State* L);
    static int addAnchor(lua_State* L);
    static int hitTests(lua_State* L);
    static int addHitTest(lua_State* L);
    static int cameras(lua_State* L);
    static int depths(lua_State* L);
    static int depthAt(lua_State* L);
    static int light(lua_State* L);
    static int close(lua_State* L);
};

} // namespace haylen::lua::xr
