// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `804943ae1f5b876b9fa6628b8d10a426e1b987a9f963a00cbf493f691ca78a7b`.
#pragma once

#include <array>
#include <lua.hpp>

#include "haylen/input/EventType.hpp"
#include "haylen/input/FilterClient.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/TypeConverter.hpp"

namespace haylen::lua::input {

// The client of the interface `haylen.input.Filter` for scripts, a userdata whose methods call the functions of the object that the C++ layer handed over. A filter that a plugin adds, which hears the input of the player as it arrives, before the input, the UI and the app read it, and takes what it handles itself.
class FilterClientBinding final {
  public:
    static constexpr const char* kMetatable = "haylen.input.Filter";

    // The methods of the client, which `lua::ContractClients::install` puts in its metatable.
    [[nodiscard]] static const luaL_Reg* getMethods() noexcept {
        static constexpr std::array<luaL_Reg, 2> methods{{
            {"filter", &filter},
            {nullptr, nullptr},
        }};
        return methods.data();
    }

  private:
    static int filter(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::input::FilterClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto input = readInputFilterInput(L, 2, storage);
            const auto result = client.filter(input);
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    [[nodiscard]] static haylen::input::FilterClient::Input readInputFilterInput(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        luaL_checktype(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::input::FilterClient::Input result;
        lua_getfield(L, table, "type");
        if (!lua_isnil(L, -1)) {
            result.type = haylen::lua::Stack::read<haylen::input::EventType>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "key");
        if (!lua_isnil(L, -1)) {
            result.key = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, -1));
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "repeat");
        if (!lua_isnil(L, -1)) {
            result.repeat = haylen::lua::Stack::read<bool>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "shift");
        if (!lua_isnil(L, -1)) {
            result.shift = haylen::lua::Stack::read<bool>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "control");
        if (!lua_isnil(L, -1)) {
            result.control = haylen::lua::Stack::read<bool>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "alt");
        if (!lua_isnil(L, -1)) {
            result.alt = haylen::lua::Stack::read<bool>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "super");
        if (!lua_isnil(L, -1)) {
            result.super = haylen::lua::Stack::read<bool>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "character");
        if (!lua_isnil(L, -1)) {
            result.character = haylen::lua::Stack::read<std::uint32_t>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "button");
        if (!lua_isnil(L, -1)) {
            result.button = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, -1));
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "position");
        if (!lua_isnil(L, -1)) {
            result.position = haylen::lua::Stack::read<haylen::math::Vec2>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "delta");
        if (!lua_isnil(L, -1)) {
            result.delta = haylen::lua::Stack::read<haylen::math::Vec2>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "scroll");
        if (!lua_isnil(L, -1)) {
            result.scroll = haylen::lua::Stack::read<haylen::math::Vec2>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "precise");
        if (!lua_isnil(L, -1)) {
            result.precise = haylen::lua::Stack::read<bool>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "rotation");
        if (!lua_isnil(L, -1)) {
            result.rotation = haylen::lua::Stack::read<float>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "touch");
        if (!lua_isnil(L, -1)) {
            result.touch = haylen::lua::Stack::read<std::uint64_t>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "display");
        if (!lua_isnil(L, -1)) {
            result.display = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, -1));
        }
        lua_pop(L, 1);
        return result;
    }
};

} // namespace haylen::lua::input
