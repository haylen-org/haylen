#include "haylen/lua/Binding.hpp"

#include <stdexcept>
#include <string>

#include "haylen/core/Engine.hpp"
#include "haylen/lua/Runtime.hpp"
#include "haylen/lua/ScriptPlugin.hpp"
#include "varn/runtime/Runtime.h"

namespace haylen::lua {

void Binding::preload(lua_State* L, const char* name, lua_CFunction opener) {
    if (!Runtime::getEngine(L).getService<ScriptPlugin>().getRuntime().addModule(name, opener)) {
        throw std::runtime_error("The Lua module \"" + std::string(name) + "\" cannot be added, because a built-in module, such as \"json\", or another module of the engine already has its name. Give the module another name.");
    }
}

void Binding::replace(lua_State* L, const char* name, lua_CFunction opener) {
    lua_getglobal(L, "package");
    lua_getfield(L, -1, "preload");
    if (lua_getfield(L, -1, name) == LUA_TNIL) {
        lua_pop(L, 3);
        throw std::runtime_error("The Lua module \"" + std::string(name) + "\" cannot replace a module of the engine, because no module of the engine has its name. Add it as a module of its own.");
    }

    lua_pop(L, 1);
    lua_pushcfunction(L, opener);
    lua_setfield(L, -2, name);
    lua_getfield(L, -2, "loaded");
    lua_pushnil(L);
    lua_setfield(L, -2, name);
    lua_pop(L, 3);
}

void Binding::newModule(lua_State* L, const luaL_Reg* functions) {
    lua_newtable(L);
    luaL_setfuncs(L, functions, 0);
}

} // namespace haylen::lua
