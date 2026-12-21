#pragma once

struct lua_State;

namespace haylen::lua::navigation2d {

// Installs `haylen.navigation2d` with its grids, maps, flow fields, hierarchies, graphs, source geometry, navigation meshes, query filters, crowds, avoidance and steering agents.
class Navigation2DBinding final {
  public:
    static void install(lua_State* L);

  private:
    static int open(lua_State* L);
};

} // namespace haylen::lua::navigation2d
