#include "development/ModuleSnapshot.hpp"

#include "varn/json/JsonSerializer.h"

namespace haylen::lua::development {

bool ModuleSnapshot::isMergeable(lua_State* L, int index) {
    if (lua_type(L, index) != LUA_TTABLE) {
        return false;
    }

    if (lua_getmetatable(L, index) == 0) {
        return true;
    }

    const bool marked = isJsonMarker(L, lua_gettop(L));
    lua_pop(L, 1);

    if (marked) {
        return true;
    }

    return isPrototype(L, index);
}

bool ModuleSnapshot::isPrototype(lua_State* L, int index) {
    if (lua_type(L, index) != LUA_TTABLE) {
        return false;
    }

    const int table = lua_absindex(L, index);
    lua_pushliteral(L, "__index");
    lua_rawget(L, table);
    const bool prototype = lua_rawequal(L, -1, table) != 0;
    lua_pop(L, 1);
    return prototype;
}

bool ModuleSnapshot::isJsonMarker(lua_State* L, int metatable) {
    luaL_getmetatable(L, varn::json::JsonSerializer::kArrayMetatable);
    luaL_getmetatable(L, varn::json::JsonSerializer::kObjectMetatable);
    const bool marker = lua_rawequal(L, metatable, -2) != 0 || lua_rawequal(L, metatable, -1) != 0;
    lua_pop(L, 2);
    return marker;
}

void ModuleSnapshot::push(lua_State* L, int value, int upvalues, int globals, int creators, std::string_view path, int keys) {
    const int valueIndex = lua_absindex(L, value);
    const int upvaluesIndex = lua_absindex(L, upvalues);
    const int globalsIndex = lua_absindex(L, globals);
    const int creatorsIndex = lua_absindex(L, creators);
    const int keysIndex = keys != 0 ? lua_absindex(L, keys) : 0;
    lua_createtable(L, 0, 4);
    const int snapshot = lua_gettop(L);
    lua_newtable(L);
    lua_pushvalue(L, -1);
    lua_setfield(L, snapshot, "metatables");
    const int metatables = lua_gettop(L);
    lua_newtable(L);
    const int copies = lua_gettop(L);
    Copying copying{.copies = copies, .metatables = metatables, .creators = creatorsIndex, .keys = keysIndex, .path = path};
    copy(L, valueIndex, 0, copying);
    lua_setfield(L, snapshot, "value");
    copy(L, upvaluesIndex, 0, copying);
    lua_setfield(L, snapshot, "upvalues");
    copy(L, globalsIndex, 0, copying);
    lua_setfield(L, snapshot, "globals");
    claim(L, copies, creatorsIndex, path);
    lua_settop(L, snapshot);
}

// Every original table that the snapshot copied and no module claimed yet becomes a table of the module.
void ModuleSnapshot::claim(lua_State* L, int copies, int creators, std::string_view path) {
    lua_pushnil(L);
    while (lua_next(L, copies) != 0) {
        lua_pop(L, 1);
        lua_pushvalue(L, -1);
        if (lua_rawget(L, creators) == LUA_TNIL) {
            lua_pushvalue(L, -2);
            lua_pushlstring(L, path.data(), path.size());
            lua_rawset(L, creators);
        }

        lua_pop(L, 1);
    }
}

bool ModuleSnapshot::isForeign(lua_State* L, int index, const Copying& copying) {
    lua_pushvalue(L, index);
    const bool foreign = lua_rawget(L, copying.creators) == LUA_TSTRING && copying.path != lua_tostring(L, -1);
    lua_pop(L, 1);
    return foreign;
}

// Keys keep their identity, or become the live table that replaces them, because the live tables a snapshot is compared with use the same keys. Every table of the module itself is copied, however many it made, so a reload tells which ones the app changed.
void ModuleSnapshot::copy(lua_State* L, int value, int depth, Copying& copying) {
    luaL_checkstack(L, 6, "The snapshot of a module is too deep.");
    const bool copied = isMergeable(L, value) || (depth == 0 && lua_istable(L, value));
    if (!copied) {
        lua_pushvalue(L, value);
        return;
    }

    lua_pushvalue(L, value);
    if (lua_rawget(L, copying.copies) != LUA_TNIL) {
        return;
    }

    lua_pop(L, 1);

    const bool foreign = isForeign(L, value, copying);
    if (depth > kMaxDepth || (foreign && copying.budget <= 0)) {
        lua_pushvalue(L, value);
        return;
    }

    lua_newtable(L);
    const int result = lua_gettop(L);
    lua_pushvalue(L, value);
    lua_pushvalue(L, result);
    lua_rawset(L, copying.copies);

    if (!foreign) {
        copyMetatable(L, value, result, depth, copying);
    }

    lua_pushnil(L);
    while (lua_next(L, value) != 0) {
        if (foreign) {
            --copying.budget;
        }

        copy(L, lua_gettop(L), depth + 1, copying);
        lua_pushvalue(L, -3);
        if (copying.keys != 0 && lua_istable(L, -1)) {
            lua_pushvalue(L, -1);
            if (lua_rawget(L, copying.keys) == LUA_TTABLE) {
                lua_replace(L, -2);
            } else {
                lua_pop(L, 1);
            }
        }

        lua_insert(L, -2);
        lua_rawset(L, result);
        lua_pop(L, 1);
    }
}

// A copy never takes a metatable itself, so no finalizer or other metamethod of the app ever runs on it.
void ModuleSnapshot::copyMetatable(lua_State* L, int value, int result, int depth, Copying& copying) {
    if (lua_getmetatable(L, value) == 0) {
        return;
    }

    const int metatable = lua_gettop(L);
    if (isMergeable(L, metatable) && !isJsonMarker(L, metatable)) {
        lua_pushvalue(L, result);
        copy(L, metatable, depth + 1, copying);
        lua_rawset(L, copying.metatables);
    }

    lua_settop(L, metatable - 1);
}

bool ModuleSnapshot::equals(lua_State* L, int live, int base) {
    const int liveIndex = lua_absindex(L, live);
    const int baseIndex = lua_absindex(L, base);
    lua_newtable(L);
    int budget = kMaxEntries;
    const bool same = compare(L, liveIndex, baseIndex, lua_gettop(L), 0, budget);
    lua_pop(L, 1);
    return same;
}

// A pair of tables met again counts as equal, which ends cycles, and a table past the bounds counts as changed.
bool ModuleSnapshot::compare(lua_State* L, int live, int base, int visited, int depth, int& budget) {
    luaL_checkstack(L, 6, "The snapshot of a module is too deep.");
    if (lua_rawequal(L, live, base) != 0) {
        return true;
    }

    if (lua_type(L, base) != LUA_TTABLE || !isMergeable(L, live) || depth > kMaxDepth || budget <= 0) {
        return false;
    }

    lua_pushvalue(L, base);
    const bool met = lua_rawget(L, visited) != LUA_TNIL;
    lua_pop(L, 1);

    if (met) {
        return true;
    }

    lua_pushvalue(L, base);
    lua_pushvalue(L, live);
    lua_rawset(L, visited);

    int count = 0;
    lua_pushnil(L);
    while (lua_next(L, base) != 0) {
        --budget;
        ++count;
        lua_pushvalue(L, -2);
        lua_rawget(L, live);
        const bool same = compare(L, lua_gettop(L), lua_gettop(L) - 1, visited, depth + 1, budget);
        lua_pop(L, 2);
        if (!same) {
            lua_pop(L, 1);
            return false;
        }
    }

    lua_pushnil(L);
    while (lua_next(L, live) != 0) {
        lua_pop(L, 1);
        if (--count < 0) {
            lua_pop(L, 1);
            return false;
        }
    }

    return count == 0;
}

} // namespace haylen::lua::development
