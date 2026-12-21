#pragma once

struct lua_State;

namespace haylen::lua::physics2d {

// Installs the functions of `haylen.physics2d` that attach the trees of 2D nodes to worlds, whose `body2d` components build in them, and that find the body of a `body2d` component.
class BodyComponent2DBinding final {
  public:
    static void install(lua_State* L);

    // Adds `attachTree`, `detachTree` and `body` to the module table on the top of the stack.
    static void addFunctions(lua_State* L);

  private:
    // The world objects of the state that trees were attached to, by the address of their world, held weakly, so a component hands out its body with the world object of its tree.
    static constexpr const char* kWorlds = "haylen.attachedWorlds2D";

    static int attachTree(lua_State* L);
    static int detachTree(lua_State* L);
    static int componentBody(lua_State* L);
};

} // namespace haylen::lua::physics2d
