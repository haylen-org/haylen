#pragma once

#include "haylen/viewport/ViewportClient.hpp"

struct lua_State;

namespace haylen::lua::viewport {

// Installs `haylen.viewport`, which maps the design units of the app onto the window: the design size, the visible, safe and pixel rectangles, the cutouts, the reserved edges, the scaling and the simulated safe area.
class ViewportBinding final {
  public:
    static void install(lua_State* L);

  private:
    [[nodiscard]] static haylen::viewport::ViewportClient getClient(lua_State* L);
    static int designSize(lua_State* L);
    static int visibleRect(lua_State* L);
    static int safeRect(lua_State* L);
    static int cutouts(lua_State* L);
    static int reservedInsets(lua_State* L);
    static int pixelRect(lua_State* L);
    static int pixelsPerUnit(lua_State* L);
    static int toDesign(lua_State* L);
    static int toFramebuffer(lua_State* L);
    static int scaling(lua_State* L);
    static int setScaling(lua_State* L);
    static int setDesignSize(lua_State* L);
    static int safeAreaSimulation(lua_State* L);
    static int setSafeAreaSimulation(lua_State* L);
    static int open(lua_State* L);
};

} // namespace haylen::lua::viewport
