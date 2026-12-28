#include "haylen/lua/TypeTable.hpp"

#include <algorithm>
#include <memory>
#include <new>

namespace haylen::lua {

std::size_t& TypeTable::getCount() noexcept {
    static std::size_t numbers = 0;
    return numbers;
}

std::size_t TypeTable::takeNumber() noexcept {
    return getCount()++;
}

TypeTable* TypeTable::find(lua_State* L) noexcept {
    lua_rawgetp(L, LUA_REGISTRYINDEX, &kKey);
    auto* table = static_cast<TypeTable*>(lua_touserdata(L, -1));
    lua_pop(L, 1);
    return table;
}

TypeTable& TypeTable::take(lua_State* L) {
    if (TypeTable* found = find(L)) {
        return *found;
    }

    auto* table = std::construct_at(static_cast<TypeTable*>(lua_newuserdatauv(L, sizeof(TypeTable), 1)));
    lua_rawsetp(L, LUA_REGISTRYINDEX, &kKey);
    return *table;
}

void TypeTable::grow(lua_State* L, std::size_t size) {
    lua_rawgetp(L, LUA_REGISTRYINDEX, &kKey);
    auto* grown = static_cast<Entry*>(lua_newuserdatauv(L, sizeof(Entry) * size, 0));
    std::uninitialized_default_construct_n(grown, size);
    std::copy_n(entries, count, grown);

    entries = grown;
    count = size;
    lua_setiuservalue(L, -2, 1);
    lua_pop(L, 1);
}

void TypeTable::add(lua_State* L, int metatable, std::size_t number) {
    const int index = lua_absindex(L, metatable);
    TypeTable& table = take(L);
    if (number >= table.count) {
        table.grow(L, std::max(getCount(), number + 1));
    }

    Entry& entry = table.entries[number];
    const void* address = lua_topointer(L, index);
    if (entry.metatable == address) {
        return;
    }

    lua_pushvalue(L, index);
    entry.reference = luaL_ref(L, LUA_REGISTRYINDEX);
    entry.metatable = address;
}

bool TypeTable::matches(lua_State* L, int index, std::size_t number) noexcept {
    if (lua_type(L, index) != LUA_TUSERDATA || lua_getmetatable(L, index) == 0) {
        return false;
    }

    const void* metatable = lua_topointer(L, -1);
    lua_pop(L, 1);
    const TypeTable* table = find(L);
    return table != nullptr && number < table->count && table->entries[number].metatable == metatable;
}

void TypeTable::apply(lua_State* L, std::size_t number) {
    const TypeTable* table = find(L);
    const int reference = table != nullptr && number < table->count ? table->entries[number].reference : LUA_NOREF;
    lua_rawgeti(L, LUA_REGISTRYINDEX, reference);
    lua_setmetatable(L, -2);
}

} // namespace haylen::lua
