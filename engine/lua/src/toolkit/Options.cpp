#include "haylen/lua/Options.hpp"

#include "haylen/lua/ValueCheck.hpp"

namespace haylen::lua {

Options::Options(lua_State* L, int index, std::span<const Table::FieldNames> accepted) : Options(L, index) {
    ValueCheck::requireType(L, index, LUA_TTABLE);
    Table::checkFields(L, table, accepted);
}

Options::Options(lua_State* L, int index) : state(L), table(lua_absindex(L, index)) {}

Options Options::unchecked(lua_State* L, int index) {
    return Options(L, index);
}

bool Options::push(const char* field) const {
    if (lua_getfield(state, table, field) != LUA_TNIL) {
        return true;
    }

    lua_pop(state, 1);
    return false;
}

std::optional<Options> Options::find(lua_State* L, int index, std::span<const Table::FieldNames> accepted) {
    if (lua_isnoneornil(L, index)) {
        return std::nullopt;
    }

    luaL_checktype(L, index, LUA_TTABLE);
    return Options(L, index, accepted);
}

} // namespace haylen::lua
