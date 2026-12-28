#include "haylen/lua/Table.hpp"

#include <algorithm>
#include <format>
#include <stdexcept>
#include <string>

#include "haylen/core/SimilarName.hpp"

namespace haylen::lua {

void Table::checkFields(lua_State* L, int index, std::span<const FieldNames> allowed) {
    const int table = lua_absindex(L, index);
    lua_pushnil(L);
    while (lua_next(L, table) != 0) {
        lua_pop(L, 1);
        if (lua_type(L, -1) != LUA_TSTRING) {
            throw std::invalid_argument("Option tables only accept string keys.");
        }

        const std::string_view key = lua_tostring(L, -1);
        const bool known = std::any_of(allowed.begin(), allowed.end(), [key](FieldNames names) { return std::find(names.begin(), names.end(), key) != names.end(); });
        if (!known) {
            refuseKey(key, {}, allowed);
        }
    }
}

std::optional<std::string_view> Table::findKey(lua_State* L, FieldNames own, std::initializer_list<FieldNames> extras) {
    if (lua_type(L, -2) != LUA_TSTRING) {
        throw std::invalid_argument("Option tables only accept string keys.");
    }

    std::size_t length = 0;
    const char* text = lua_tolstring(L, -2, &length);
    const std::string_view key{text, length};
    if (std::find(own.begin(), own.end(), key) != own.end()) {
        return key;
    }

    if (std::none_of(extras.begin(), extras.end(), [key](FieldNames names) { return std::find(names.begin(), names.end(), key) != names.end(); })) {
        refuseKey(key, own, extras);
    }

    return std::nullopt;
}

void Table::refuseKey(std::string_view key, FieldNames own, std::span<const FieldNames> extras) {
    haylen::core::SimilarName similar(key);
    for (const std::string_view name : own) {
        similar.offer(name);
    }

    for (const FieldNames names : extras) {
        for (const std::string_view name : names) {
            similar.offer(name);
        }
    }

    throw std::invalid_argument(std::format("Unknown option \"{}\".{}", key, similar.getQuestion()));
}

void Table::requireType(lua_State* L, std::string_view field, int type) {
    if (lua_type(L, -1) == type) {
        return;
    }

    lua_pushfstring(L, "%s expected, got %s", lua_typename(L, type), luaL_typename(L, -1));
    raiseFieldError(L, field);
}

void Table::requireItemType(lua_State* L, std::string_view field, lua_Integer item, int type) {
    if (lua_type(L, -1) == type) {
        return;
    }

    lua_pushfstring(L, "%s expected, got %s", lua_typename(L, type), luaL_typename(L, -1));
    raiseError(L, std::format("The item {} of \"{}\"", item, field));
}

int Table::raiseFieldError(lua_State* L, std::string_view field) {
    return raiseError(L, std::format("The option \"{}\"", field));
}

int Table::raiseError(lua_State* L, const std::string& subject) {
    // The protected reader failed as an anonymous function, so only the reason in the parentheses of its argument error is kept. A reason that is a sentence of its own keeps its period.
    std::string reason = lua_type(L, -1) == LUA_TSTRING ? lua_tostring(L, -1) : "its value cannot be read";
    if (const std::size_t open = reason.find(" ("); reason.starts_with("bad argument") && open != std::string::npos && reason.ends_with(')')) {
        reason = reason.substr(open + 2, reason.size() - open - 3);
    }

    if (!reason.ends_with('.')) {
        reason += '.';
    }

    lua_pop(L, 1);

    // A function that the engine or `pcall` calls has no name in the call, so the sentence names only the option.
    lua_Debug frame{};
    const bool named = lua_getstack(L, 0, &frame) != 0 && lua_getinfo(L, "n", &frame) != 0 && frame.name != nullptr;
    throw std::runtime_error(named ? std::format("{} of \"{}\" is invalid: {}", subject, frame.name, reason) : std::format("{} is invalid: {}", subject, reason));
}

} // namespace haylen::lua
