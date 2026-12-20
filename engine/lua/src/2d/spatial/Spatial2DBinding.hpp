#pragma once

struct lua_State;

namespace haylen::lua::spatial2d {

// Installs `haylen.spatial2d` with its spatial structures and its grid algorithms.
class Spatial2DBinding final {
  public:
    static void install(lua_State* L);

  private:
    static int open(lua_State* L);
};

} // namespace haylen::lua::spatial2d
