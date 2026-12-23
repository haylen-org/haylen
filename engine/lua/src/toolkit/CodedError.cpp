#include "haylen/lua/CodedError.hpp"

#include "haylen/lua/Binding.hpp"
#include "haylen/lua/JsonConverter.hpp"
#include "haylen/lua/Stack.hpp"

namespace haylen::lua {

void CodedError::push(lua_State* L, std::string_view code, std::string_view message, const haylen::core::Json& data) {
    lua_createtable(L, 0, 3);
    Stack::push(L, message);
    lua_setfield(L, -2, "message");
    Stack::push(L, code);
    lua_setfield(L, -2, "code");

    if (!data.is_null()) {
        JsonConverter::push(L, data);
        lua_setfield(L, -2, "data");
    }

    if (luaL_newmetatable(L, kType) != 0) {
        lua_pushcfunction(L, &Binding::native<&toText>);
        lua_setfield(L, -2, "__tostring");
    }

    lua_setmetatable(L, -2);
}

// A script may replace the fields of the table, so a message that is no text reads as the kind of the value.
int CodedError::toText(lua_State* L) {
    if (lua_istable(L, 1) && lua_getfield(L, 1, "message") == LUA_TSTRING) {
        return 1;
    }

    lua_pushliteral(L, "The failure has no message.");
    return 1;
}

} // namespace haylen::lua
