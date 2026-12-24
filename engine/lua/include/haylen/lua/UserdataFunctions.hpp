#pragma once

#include <lua.hpp>

#include <string>
#include <vector>

namespace haylen::lua {

// Keeps one function for each type of userdata under a key of the registry of Lua, by which a part of the engine does its work with any userdata whose binding gave it a function, such as the parts of the snapshots.
template <typename Function> class UserdataFunctions final {
  public:
    explicit constexpr UserdataFunctions(const char* key) noexcept : registryKey(key) {}

    // Keeps the function of the userdata whose metatable has the name.
    void add(lua_State* L, const char* typeName, Function function) const {
        luaL_getsubtable(L, LUA_REGISTRYINDEX, registryKey);
        auto* stored = static_cast<Function*>(lua_newuserdatauv(L, sizeof(Function), 0));
        *stored = function;
        lua_setfield(L, -2, typeName);
        lua_pop(L, 1);
    }

    // Returns the function of the userdata at the index, or null for any other value and for a type without one. The metatable is read raw, since the metatables of the engine hide themselves from scripts.
    [[nodiscard]] Function find(lua_State* L, int index) const {
        const int object = lua_absindex(L, index);
        if (lua_type(L, object) != LUA_TUSERDATA || lua_getmetatable(L, object) == 0) {
            return nullptr;
        }

        lua_pushliteral(L, "__name");
        lua_rawget(L, -2);
        luaL_getsubtable(L, LUA_REGISTRYINDEX, registryKey);
        lua_pushvalue(L, -2);
        lua_rawget(L, -2);
        const auto* stored = static_cast<const Function*>(lua_touserdata(L, -1));
        const Function function = stored != nullptr ? *stored : nullptr;
        lua_pop(L, 4);
        return function;
    }

    // The names of the types of userdata that have a function, in no order.
    [[nodiscard]] std::vector<std::string> listTypes(lua_State* L) const {
        std::vector<std::string> names;
        luaL_getsubtable(L, LUA_REGISTRYINDEX, registryKey);
        lua_pushnil(L);
        while (lua_next(L, -2) != 0) {
            lua_pop(L, 1);
            names.emplace_back(lua_tostring(L, -1));
        }

        lua_pop(L, 1);
        return names;
    }

  private:
    const char* registryKey;
};

} // namespace haylen::lua
