// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `64cc2be8659189c0be82269b7c27aa46076c55df160e694f646be95106ef6885`.
#pragma once

#include <array>
#include <lua.hpp>

#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/net/LobbyConnectionClient.hpp"

namespace haylen::lua::net {

// The client of the interface `haylen.net.LobbyConnection` for scripts, a userdata whose methods call the functions of the object that the C++ layer handed over. The connection of the player to a lobby server, which `Lobbies` opened. While it lasts, its name in `Matchmakers` hosts, joins and finds the lobbies of the server, and the same name in `Transports` opens the peers of a lobby. The one who opened it lets it go once with `release`, which leaves every lobby and ends the connection to the server.
class LobbyConnectionClientBinding final {
  public:
    static constexpr const char* kMetatable = "haylen.net.LobbyConnection";

    // The methods of the client, which `lua::ContractClients::install` puts in its metatable.
    [[nodiscard]] static const luaL_Reg* getMethods() noexcept {
        static constexpr std::array<luaL_Reg, 4> methods{{
            {"getState", &getState},
            {"getFailure", &getFailure},
            {"release", &release},
            {nullptr, nullptr},
        }};
        return methods.data();
    }

  private:
    static int getState(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::net::LobbyConnectionClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto result = client.getState();
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    static int getFailure(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::net::LobbyConnectionClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto result = client.getFailure();
            pushNetLobbyConnectionFailure(L, result);
            return 1;
        });
        // clang-format on
    }

    static int release(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::net::LobbyConnectionClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            client.release();
            haylen::lua::ContractValues::endObject(L, 1);
            return 0;
        });
        // clang-format on
    }

    static void pushNetLobbyConnectionFailure(lua_State* L, const haylen::net::LobbyConnectionClient::Failure& value) {
        lua_createtable(L, 0, 2);
        haylen::lua::Stack::push(L, value.code);
        lua_setfield(L, -2, "code");
        haylen::lua::Stack::push(L, value.message);
        lua_setfield(L, -2, "message");
    }
};

} // namespace haylen::lua::net
