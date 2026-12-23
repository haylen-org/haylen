#pragma once

struct lua_State;

namespace haylen::lua::procedural3d {

// Installs `haylen.procedural3d` with the functions and classes of the binding of each generator.
class Procedural3DBinding final {
  public:
    static void install(lua_State* L);

  private:
    static int open(lua_State* L);
};

} // namespace haylen::lua::procedural3d
