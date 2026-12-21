// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `cf345b2887f65f56cec370dab0f778b06a153f943a12ba4ecad2220b96182bec`.
#pragma once

#include <array>
#include <lua.hpp>

#include "haylen/input/UsersClient.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/Stack.hpp"

namespace haylen::lua::input {

// The client of the service `haylen.input.Users` for scripts, a userdata whose methods call the functions of the object that the C++ layer handed over. The players of a local multiplayer app, each paired with the devices that only that player uses: the keyboard, the mouse and one gamepad, which no other user holds, and the virtual controls under a prefix of its own. Each user reads its devices through an action map of its own, which follows its pairing. A user whose gamepad disconnects is lost until a gamepad connects at the same place again. Users and gamepads count from 1.
class UsersClientBinding final {
  public:
    static constexpr const char* kMetatable = "haylen.input.Users";

    // The methods of the client, which `lua::ContractClients::install` puts in its metatable.
    [[nodiscard]] static const luaL_Reg* getMethods() noexcept {
        static constexpr std::array<luaL_Reg, 6> methods{{
            {"add", &add},
            {"pair", &pair},
            {"remove", &remove},
            {"getGamepadUser", &getGamepadUser},
            {"isLost", &isLost},
            {nullptr, nullptr},
        }};
        return methods.data();
    }

  private:
    static int add(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::input::UsersClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto pairing = readInputUsersPairing(L, 2, storage);
            const auto owner = haylen::lua::ContractValues::readOwner(L, 3);
            const auto result = client.add(pairing, owner);
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    static int pair(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::input::UsersClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto user = haylen::lua::Stack::read<std::uint32_t>(L, 2);
            const auto pairing = readInputUsersPairing(L, 3, storage);
            client.pair(user, pairing);
            return 0;
        });
        // clang-format on
    }

    static int remove(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::input::UsersClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto user = haylen::lua::Stack::read<std::uint32_t>(L, 2);
            client.remove(user);
            return 0;
        });
        // clang-format on
    }

    static int getGamepadUser(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::input::UsersClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto gamepad = haylen::lua::Stack::read<std::uint32_t>(L, 2);
            const auto result = client.getGamepadUser(gamepad);
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    static int isLost(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::input::UsersClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto user = haylen::lua::Stack::read<std::uint32_t>(L, 2);
            const auto result = client.isLost(user);
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    [[nodiscard]] static haylen::input::UsersClient::Pairing readInputUsersPairing(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        luaL_checktype(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::input::UsersClient::Pairing result;
        lua_getfield(L, table, "keyboard");
        if (!lua_isnil(L, -1)) {
            result.keyboard = haylen::lua::Stack::read<bool>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "mouse");
        if (!lua_isnil(L, -1)) {
            result.mouse = haylen::lua::Stack::read<bool>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "gamepad");
        if (!lua_isnil(L, -1)) {
            result.gamepad = haylen::lua::Stack::read<std::uint32_t>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "virtualControls");
        if (!lua_isnil(L, -1)) {
            result.virtualControls = haylen::lua::Stack::read<bool>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "virtualPrefix");
        if (!lua_isnil(L, -1)) {
            result.virtualPrefix = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, -1));
        }
        lua_pop(L, 1);
        return result;
    }
};

} // namespace haylen::lua::input
