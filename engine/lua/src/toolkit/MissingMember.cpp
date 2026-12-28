#include "haylen/lua/MissingMember.hpp"

#include <format>
#include <stdexcept>
#include <utility>

#include "haylen/lua/Binding.hpp"

namespace haylen::lua {

void MissingMember::raise(lua_State* L, const std::string& subject, int key, std::initializer_list<int> tables) {
    const std::string name = luaL_tolstring(L, key, nullptr);
    lua_pop(L, 1);
    raise(L, subject, key, tables, haylen::core::SimilarName(name));
}

void MissingMember::raise(lua_State* L, const std::string& subject, int key, std::initializer_list<int> tables, haylen::core::SimilarName similar) {
    const std::string name = luaL_tolstring(L, key, nullptr);
    lua_pop(L, 1);
    for (const int table : tables) {
        lua_pushnil(L);
        while (lua_next(L, table) != 0) {
            lua_pop(L, 1);
            if (lua_type(L, -1) == LUA_TSTRING) {
                similar.offer(lua_tostring(L, -1));
            }
        }
    }

    throw std::runtime_error(std::format("{} \"{}\".{}", subject, name, similar.getQuestion()));
}

void MissingMember::guard(lua_State* L, const char* module) {
    if (!lua_istable(L, -1)) {
        return;
    }

    if (lua_getmetatable(L, -1) != 0) {
        lua_pop(L, 1);
        return;
    }

    lua_createtable(L, 0, 1);
    lua_pushstring(L, module);
    lua_pushcclosure(L, &Binding::native<&refuse>, 1);
    lua_setfield(L, -2, "__index");
    lua_setmetatable(L, -2);
}

int MissingMember::refuse(lua_State* L) {
    raise(L, std::format("The module \"{}\" has no member", lua_tostring(L, lua_upvalueindex(1))), 2, {1});
}

} // namespace haylen::lua
