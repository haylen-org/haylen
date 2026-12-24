#pragma once

struct lua_State;

namespace haylen::lua::animation3d {

// Installs `haylen.animation3d` with the classes of the bindings of its folder, from the tracks and the clips to the animators and the timelines, and the names of the face expressions.
class Animation3DBinding final {
  public:
    static void install(lua_State* L);

  private:
    static int open(lua_State* L);
};

} // namespace haylen::lua::animation3d
