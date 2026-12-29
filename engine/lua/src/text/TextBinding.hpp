#pragma once

struct lua_State;

namespace haylen::lua::text {

// Installs the classes of `haylen.text`, which lays text out once for drawing it every frame, and pushes its functions, to which the module adds the ones that share the options of a 2D draw.
class TextBinding final {
  public:
    static void install(lua_State* L);

    // Pushes a table with the functions of the module.
    static void pushFunctions(lua_State* L);
};

} // namespace haylen::lua::text
