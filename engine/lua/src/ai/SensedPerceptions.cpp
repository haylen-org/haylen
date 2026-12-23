#include "ai/SensedPerceptions.hpp"

namespace haylen::lua::ai {

void SensedPerceptions::add(lua_State* L, int senses, int perception) {
    const int base = lua_gettop(L);
    const int owner = lua_absindex(L, senses);
    const int added = lua_absindex(L, perception);
    lua::Userdata::pushField(L, owner, kPerceptions);
    if (lua_isnil(L, -1)) {
        lua_newtable(L);
        lua_createtable(L, 0, 1);
        lua_pushliteral(L, "v");
        lua_setfield(L, -2, "__mode");
        lua_setmetatable(L, -2);
        lua::Userdata::setField(L, owner, kPerceptions, -1);
    }

    lua_pushvalue(L, added);
    lua_rawsetp(L, -2, &lua::Userdata::check<haylen::ai::Perception>(L, added));
    lua_settop(L, base);
}

void SensedPerceptions::hold(lua_State* L, int senses, int perception) {
    const int base = lua_gettop(L);
    const int owner = lua_absindex(L, senses);
    const int held = lua_absindex(L, perception);
    lua::Userdata::pushField(L, owner, kEnded);
    if (lua_isnil(L, -1)) {
        lua_newtable(L);
        lua::Userdata::setField(L, owner, kEnded, -1);
    }

    lua_pushvalue(L, held);
    lua_pushboolean(L, 1);
    lua_rawset(L, -3);
    lua_settop(L, base);
}

} // namespace haylen::lua::ai
