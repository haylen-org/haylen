#include "nodes/ComponentEvents.hpp"

namespace haylen::lua::nodes {

void ComponentEvents::add(lua_State* L, const char* typeName, lua_CFunction source) {
    luaL_getsubtable(L, LUA_REGISTRYINDEX, kSources);
    lua_pushcfunction(L, source);
    lua_setfield(L, -2, typeName);
    lua_pop(L, 1);
}

bool ComponentEvents::push(lua_State* L, int component, const std::string& typeName) {
    const int held = lua_absindex(L, component);
    luaL_getsubtable(L, LUA_REGISTRYINDEX, kSources);
    if (lua_getfield(L, -1, typeName.c_str()) == LUA_TNIL) {
        lua_pop(L, 2);
        return false;
    }

    lua_remove(L, -2);
    lua_pushvalue(L, held);
    lua_call(L, 1, 1);
    return true;
}

} // namespace haylen::lua::nodes
