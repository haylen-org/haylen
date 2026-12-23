#include "haylen/lua/ValueCheck.hpp"

#include <format>
#include <string>

namespace haylen::lua {

int ValueCheck::fail(lua_State* L, int index, std::string_view reason) {
    if (index < 0) {
        lua_Debug frame{};
        const bool named = lua_getstack(L, 0, &frame) != 0 && lua_getinfo(L, "n", &frame) != 0 && frame.name != nullptr;
        throw ValueError(reason, named ? frame.name : "");
    }

    return luaL_argerror(L, index, lua_pushlstring(L, reason.data(), reason.size()));
}

// The type of a userdata is the name that its metatable gives, as in the errors of Lua itself.
int ValueCheck::failType(lua_State* L, int index, std::string_view expected) {
    const int value = lua_absindex(L, index);
    const char* actual = luaL_typename(L, value);
    if (luaL_getmetafield(L, value, "__name") == LUA_TSTRING) {
        actual = lua_tostring(L, -1);
    } else if (lua_type(L, value) == LUA_TLIGHTUSERDATA) {
        actual = "light userdata";
    }

    return fail(L, index, std::format("{} expected, got {}", expected, actual));
}

int ValueCheck::failName(lua_State* L, int index, std::string_view name, std::span<const std::string_view> names) {
    std::string reason = std::format("unknown value '{}'", name);
    if (index < 0 && names.size() <= kMaxListedNames) {
        reason += ". It takes ";
        for (std::size_t place = 0; place < names.size(); ++place) {
            const std::string_view separator = place == 0 ? "" : place + 1 == names.size() ? " or " : ", ";
            reason += std::format("{}\"{}\"", separator, names[place]);
        }

        reason += '.';
    }

    return fail(L, index, reason);
}

void ValueCheck::requireType(lua_State* L, int index, int type) {
    if (lua_type(L, index) != type) {
        failType(L, index, lua_typename(L, type));
    }
}

lua_Integer ValueCheck::readInteger(lua_State* L, int index) {
    int whole = 0;
    const lua_Integer value = lua_tointegerx(L, index, &whole);
    if (whole != 0) {
        return value;
    }

    if (lua_isnumber(L, index) != 0) {
        fail(L, index, "number has no integer representation");
    }

    failType(L, index, "number");
    return 0;
}

lua_Number ValueCheck::readNumber(lua_State* L, int index) {
    int number = 0;
    const lua_Number value = lua_tonumberx(L, index, &number);
    if (number == 0) {
        failType(L, index, "number");
    }

    return value;
}

std::string_view ValueCheck::readText(lua_State* L, int index) {
    std::size_t length = 0;
    const char* text = lua_tolstring(L, index, &length);
    if (text == nullptr) {
        failType(L, index, "string");
    }

    return {text, length};
}

void* ValueCheck::readUserdata(lua_State* L, int index, const char* name) {
    void* memory = luaL_testudata(L, index, name);
    if (memory == nullptr) {
        failType(L, index, name);
    }

    return memory;
}

} // namespace haylen::lua
