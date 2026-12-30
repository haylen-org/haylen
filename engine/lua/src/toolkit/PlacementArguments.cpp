#include "haylen/lua/PlacementArguments.hpp"

#include <format>
#include <stdexcept>

namespace haylen::lua {

void PlacementArguments::check(lua_State* L, int index, std::span<const std::string_view> parts, std::string_view call) {
    if (!lua_istable(L, index)) {
        return;
    }

    for (int argument = index + 1; argument <= lua_gettop(L); ++argument) {
        if (!lua_isnil(L, argument)) {
            return;
        }
    }

    for (const std::string_view part : parts) {
        lua_pushlstring(L, part.data(), part.size());
        const bool held = lua_rawget(L, index) != LUA_TNIL;
        lua_pop(L, 1);
        if (held) {
            throw std::runtime_error(std::format("The \"{}\" in the table of the position has no effect. Give it as an argument of its own, as in \"{}\".", part, call));
        }
    }
}

} // namespace haylen::lua
