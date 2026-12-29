#include "haylen/lua/MissingMember.hpp"

#include <format>
#include <stdexcept>
#include <string_view>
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

    setIndex(L, module, &Binding::native<&refuse>);
}

void MissingMember::guardPlugin(lua_State* L, const std::string& id) {
    if (!lua_istable(L, -1)) {
        return;
    }

    if (lua_getmetatable(L, -1) != 0) {
        lua_pop(L, 1);
        return;
    }

    lua_pushliteral(L, "__index");
    const bool prototype = lua_rawget(L, -2) != LUA_TNIL;
    lua_pop(L, 1);
    if (!prototype) {
        setIndex(L, id, &Binding::native<&refusePlugin>);
    }
}

void MissingMember::unguardPlugin(lua_State* L) {
    if (!lua_istable(L, -1) || lua_getmetatable(L, -1) == 0) {
        return;
    }

    lua_pushliteral(L, "__index");
    lua_rawget(L, -2);
    const bool guarded = lua_tocfunction(L, -1) == &Binding::native<&refusePlugin>;
    lua_pop(L, 2);
    if (guarded) {
        lua_pushnil(L);
        lua_setmetatable(L, -2);
    }
}

void MissingMember::setIndex(lua_State* L, const std::string& name, lua_CFunction index) {
    lua_createtable(L, 0, 1);
    lua_pushlstring(L, name.data(), name.size());
    lua_pushcclosure(L, index, 1);
    lua_setfield(L, -2, "__index");
    lua_setmetatable(L, -2);
}

int MissingMember::refuse(lua_State* L) {
    raise(L, std::format("The module \"{}\" has no member", lua_tostring(L, lua_upvalueindex(1))), 2, {1});
}

// The level under this function is the one that reads the name, which is a native function or none while the engine reads.
int MissingMember::refusePlugin(lua_State* L) {
    lua_Debug reader{};
    const bool script = lua_getstack(L, 1, &reader) != 0 && lua_getinfo(L, "S", &reader) != 0 && std::string_view(reader.what) != "C";
    if (!script) {
        lua_pushnil(L);
        return 1;
    }

    raise(L, std::format("The plugin \"{}\" has no member", lua_tostring(L, lua_upvalueindex(1))), 2, {1});
}

} // namespace haylen::lua
