#include "runtime/KeptObjects.hpp"

#include "haylen/lua/Userdata.hpp"

namespace haylen::lua {

// The table holds each object as a key, whose value is its part or `true`, and under the number of each part the set of the objects that depend on it.
void KeptObjects::keep(lua_State* L, int keeper, int object, std::optional<std::uint64_t> part) {
    const int owner = lua_absindex(L, keeper);
    const int kept = lua_absindex(L, object);
    const int base = lua_gettop(L);
    lua::Userdata::pushField(L, owner, kField);
    if (lua_isnil(L, -1)) {
        lua_pop(L, 1);
        lua_newtable(L);
        lua::Userdata::setField(L, owner, kField, -1);
    }

    const int helpers = lua_gettop(L);
    lua_pushvalue(L, kept);
    if (!part) {
        lua_pushboolean(L, 1);
        lua_rawset(L, helpers);
        lua_settop(L, base);
        return;
    }

    const auto key = static_cast<lua_Integer>(*part);
    lua_pushinteger(L, key);
    lua_rawset(L, helpers);
    if (lua_rawgeti(L, helpers, key) == LUA_TNIL) {
        lua_pop(L, 1);
        lua_newtable(L);
        lua_pushvalue(L, -1);
        lua_rawseti(L, helpers, key);
    }

    lua_pushvalue(L, kept);
    lua_pushboolean(L, 1);
    lua_rawset(L, -3);
    lua_settop(L, base);
}

void KeptObjects::release(lua_State* L, int keeper, int object) {
    const int kept = lua_absindex(L, object);
    const int base = lua_gettop(L);
    lua::Userdata::pushField(L, keeper, kField);
    if (lua_isnil(L, -1)) {
        lua_settop(L, base);
        return;
    }

    const int helpers = lua_gettop(L);
    lua_pushvalue(L, kept);
    const bool dependent = lua_rawget(L, helpers) == LUA_TNUMBER;
    const lua_Integer key = lua_tointeger(L, -1);
    lua_pushvalue(L, kept);
    lua_pushnil(L);
    lua_rawset(L, helpers);
    if (!dependent) {
        lua_settop(L, base);
        return;
    }

    lua_rawgeti(L, helpers, key);
    const int dependents = lua_gettop(L);
    lua_pushvalue(L, kept);
    lua_pushnil(L);
    lua_rawset(L, dependents);
    lua_pushnil(L);
    if (lua_next(L, dependents) == 0) {
        lua_pushnil(L);
        lua_rawseti(L, helpers, key);
    }

    lua_settop(L, base);
}

void KeptObjects::endPart(lua_State* L, int keeper, std::uint64_t part) {
    const int owner = lua_absindex(L, keeper);
    const int base = lua_gettop(L);

    // The end of one object may end others of the part, so each turn takes the first one that is left.
    while (true) {
        lua::Userdata::pushField(L, owner, kField);
        if (lua_isnil(L, -1) || lua_rawgeti(L, -1, static_cast<lua_Integer>(part)) != LUA_TTABLE) {
            lua_settop(L, base);
            return;
        }

        lua_pushnil(L);
        lua_next(L, -2);
        lua_pop(L, 1);
        const int object = lua_gettop(L);
        release(L, owner, object);
        lua_getfield(L, object, "destroy");
        lua_pushvalue(L, object);
        lua_call(L, 1, 0);
        lua_settop(L, base);
    }
}

void KeptObjects::take(lua_State* L, int keeper) {
    const int owner = lua_absindex(L, keeper);
    lua::Userdata::pushField(L, owner, kField);
    if (lua_isnil(L, -1)) {
        return;
    }

    lua_pushnil(L);
    lua::Userdata::setField(L, owner, kField, -1);
    lua_pop(L, 1);
}

} // namespace haylen::lua
