#pragma once

struct lua_State;

namespace haylen::lua::text {

// Installs `haylen.text`, which lays text out once for drawing it every frame.
class TextBinding final {
  public:
    static void install(lua_State* L);

  private:
    static int open(lua_State* L);
};

} // namespace haylen::lua::text
