#include "physics/BodyValues.hpp"

#include "haylen/lua/Userdata.hpp"

namespace haylen::lua::physics {

void BodyValues::addTo(lua_State* L) {
    lua_newtable(L);
    lua_createtable(L, 0, 1);
    lua_pushliteral(L, "v");
    lua_setfield(L, -2, "__mode");
    lua_setmetatable(L, -2);
    lua_setfield(L, -2, kField);
}

bool BodyValues::push(lua_State* L, int world, std::uint64_t serial) {
    lua::Userdata::pushField(L, world, kField);
    if (lua_rawgeti(L, -1, static_cast<lua_Integer>(serial)) == LUA_TNIL) {
        lua_pop(L, 2);
        return false;
    }

    lua_remove(L, -2);
    return true;
}

void BodyValues::keep(lua_State* L, int world, std::uint64_t serial) {
    const int value = lua_gettop(L);
    lua::Userdata::pushField(L, world, kField);
    lua_pushvalue(L, value);
    lua_rawseti(L, -2, static_cast<lua_Integer>(serial));
    lua_pop(L, 1);
}

} // namespace haylen::lua::physics
