#pragma once

#include <lua.hpp>

#include "2d/physics/Physics2DBinding.hpp"

namespace haylen::lua::physics2d {

// Installs the functions of `haylen.physics2d` that find the body of a `body2d` component and the node of a body, which builds in the physics world of the world of its tree.
class BodyComponent2DBinding final {
  public:
    static void install(lua_State* L);

    // Adds `body` and `node` to the module table on the top of the stack.
    static void addFunctions(lua_State* L);

    // Keeps the physics world object at the index for the bodies of the components that build in its world.
    static void addWorld(lua_State* L, int index);

    // Pushes a body or a joint, or nil once it is gone or while Lua holds no object of its physics world.
    template <typename Handle> static void pushHandle(lua_State* L, const Handle& handle) {
        if (!handle.isValid()) {
            lua_pushnil(L);
            return;
        }

        lua_getfield(L, LUA_REGISTRYINDEX, kWorlds);
        if (lua_rawgetp(L, -1, handle.getWorld()) != LUA_TNIL) {
            Physics2DBinding::push(L, -1, handle);
            lua_replace(L, -2);
        }

        lua_replace(L, -2);
    }

  private:
    // The physics world objects of the state, by the address of their world, held weakly, so a component hands out its body with the world object of its tree.
    static constexpr const char* kWorlds = "haylen.attachedWorlds2D";

    static int componentBody(lua_State* L);
    static int bodyNode(lua_State* L);
};

} // namespace haylen::lua::physics2d
