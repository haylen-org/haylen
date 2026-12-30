#include "toolkit/ModuleReplacement.hpp"

#include <lua.hpp>

#include "haylen/lua/Binding.hpp"

namespace haylen::lua {

// The upvalues of `inner` are the name of the module, the loader under the replacement and the value of that loader, nil until something built it.
void ModuleReplacement::push(lua_State* L, const char* name) {
    const int function = lua_gettop(L);
    lua_pushstring(L, name);
    lua_getfield(L, LUA_REGISTRYINDEX, LUA_PRELOAD_TABLE);
    lua_getfield(L, -1, name);
    lua_remove(L, -2);
    lua_getfield(L, LUA_REGISTRYINDEX, LUA_LOADED_TABLE);
    lua_getfield(L, -1, name);
    lua_remove(L, -2);
    lua_pushcclosure(L, &Binding::native<&openInner>, 3);

    lua_pushvalue(L, function);
    lua_pushvalue(L, -2);
    lua_pushcclosure(L, &Binding::native<&load>, 2);
    lua_replace(L, function);
}

void ModuleReplacement::setLoader(lua_State* L, const char* name) {
    lua_getfield(L, LUA_REGISTRYINDEX, LUA_PRELOAD_TABLE);
    lua_insert(L, -2);
    lua_setfield(L, -2, name);
    lua_getfield(L, LUA_REGISTRYINDEX, LUA_LOADED_TABLE);
    lua_pushnil(L);
    lua_setfield(L, -2, name);
    lua_pop(L, 2);
}

void ModuleReplacement::restore(lua_State* L, const char* name) {
    const int inner = lua_gettop(L);
    lua_getupvalue(L, inner, 2);
    setLoader(L, name);
    lua_getfield(L, LUA_REGISTRYINDEX, LUA_LOADED_TABLE);
    lua_getupvalue(L, inner, 3);
    lua_setfield(L, -2, name);
    lua_settop(L, inner - 1);
}

void ModuleReplacement::setInner(lua_State* L) {
    lua_setupvalue(L, -2, 2);
    lua_pop(L, 1);
}

void ModuleReplacement::dropValue(lua_State* L) {
    lua_pushnil(L);
    lua_setupvalue(L, -2, 3);
    lua_pop(L, 1);
}

// The function `require` calls the loader with the name of the module.
int ModuleReplacement::load(lua_State* L) {
    lua_settop(L, 1);
    lua_pushvalue(L, lua_upvalueindex(1));
    lua_insert(L, 1);
    lua_pushvalue(L, lua_upvalueindex(2));
    lua_call(L, 2, 1);
    return 1;
}

// A loader that returns nothing counts as loaded with the value true, as `require` counts it.
int ModuleReplacement::openInner(lua_State* L) {
    if (lua_toboolean(L, lua_upvalueindex(3)) != 0) {
        lua_pushvalue(L, lua_upvalueindex(3));
        return 1;
    }

    lua_pushvalue(L, lua_upvalueindex(2));
    lua_pushvalue(L, lua_upvalueindex(1));
    lua_pushliteral(L, ":preload:");
    lua_call(L, 2, 1);
    if (lua_isnil(L, -1)) {
        lua_pop(L, 1);
        lua_pushboolean(L, 1);
    }

    lua_copy(L, -1, lua_upvalueindex(3));
    return 1;
}

} // namespace haylen::lua
