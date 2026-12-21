#include "haylen/lua/SnapshotSubjects.hpp"

namespace haylen::lua {

void SnapshotSubjects::addMaker(lua_State* L, const char* name, Maker maker) {
    luaL_getsubtable(L, LUA_REGISTRYINDEX, kRegistryKey);
    auto* stored = static_cast<Maker*>(lua_newuserdatauv(L, sizeof(Maker), 0));
    *stored = maker;
    lua_setfield(L, -2, name);
    lua_pop(L, 1);
}

// The name of the metatable of a userdata names its type, and the metatable is read raw, since the metatables of the engine hide themselves from scripts.
std::unique_ptr<haylen::core::SnapshotPartProvider> SnapshotSubjects::find(lua_State* L, int index, std::string_view name) {
    const int object = lua_absindex(L, index);
    if (lua_type(L, object) != LUA_TUSERDATA || lua_getmetatable(L, object) == 0) {
        return nullptr;
    }

    lua_getfield(L, -1, "__name");
    luaL_getsubtable(L, LUA_REGISTRYINDEX, kRegistryKey);
    lua_pushvalue(L, -2);
    lua_rawget(L, -2);
    const auto* stored = static_cast<const Maker*>(lua_touserdata(L, -1));
    const Maker maker = stored != nullptr ? *stored : nullptr;
    lua_pop(L, 4);
    return maker != nullptr ? maker(L, object, name) : nullptr;
}

} // namespace haylen::lua
