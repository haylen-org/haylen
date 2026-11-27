#pragma once

struct lua_State;

namespace haylen::lua::graphics3d {

// Installs `haylen.graphics3d` with its cameras and meshes.
class Graphics3DBinding final {
  public:
    static void install(lua_State* L);

  private:
    static int open(lua_State* L);
};

} // namespace haylen::lua::graphics3d
