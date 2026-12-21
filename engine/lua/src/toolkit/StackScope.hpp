#pragma once

#include <lua.hpp>

namespace haylen::lua {

// Restores the top of the Lua stack when it goes out of scope, also when a C++ exception leaves the scope early. It never holds code that raises a Lua error, since restoring the top while the error unwinds would drop the value that was raised.
class StackScope final {
  public:
    explicit StackScope(lua_State* L) noexcept : state(L), top(lua_gettop(L)) {}
    ~StackScope() {
        lua_settop(state, top);
    }

    StackScope(const StackScope&) = delete;
    StackScope& operator=(const StackScope&) = delete;

  private:
    lua_State* state;
    int top;
};

} // namespace haylen::lua
