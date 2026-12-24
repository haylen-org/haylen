// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `dd5de770af8a1062910410bd3ce467ac4ec04cb65c9d4c4dbd4618ee927146d0`.
#pragma once

#include <exception>
#include <lua.hpp>
#include <string_view>

#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/ScriptedProvider.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/net/LobbyServerClient.hpp"
#include "haylen/net/LobbyServerProvider.hpp"
#include "haylen/net/PeerClient.hpp"

namespace haylen::lua::net {

// The provider of the interface `haylen.net.LobbyServer` that a Lua table gives, calling the method of the table with the name of each function. A lobby server that `Lobbies` opened: the meeting place of the players of a game over the server peers that it is given, such as those of a WebSocket session for pages and of a UDP session for native apps. The network plugin serves it in every frame. The one who opened it lets it go once with `release`, which ends every lobby and the connections of its players.
class ScriptedLobbyServerProvider final : public haylen::net::LobbyServerProvider, public haylen::lua::ScriptedProvider {
  public:
    ScriptedLobbyServerProvider() noexcept : ScriptedProvider(kName) {}

    static constexpr std::string_view kName = "haylen.net.LobbyServer";

    [[nodiscard]] HaylenObject getProvidedObject() noexcept override {
        return getObject();
    }

    void addPeer(haylen::net::PeerClient peer) override {
        // clang-format off
        runMethod("addPeer", [&](lua_State* L) {
            haylen::lua::ContractValues::pushObject(L, peer.getObject(), "haylen.net.Peer");
            callMethod(L, 1, 0);
        });
        // clang-format on
    }

    [[nodiscard]] haylen::net::LobbyServerClient::Stats getStats() noexcept override {
        haylen::net::LobbyServerClient::Stats result{};
        try {
            // clang-format off
            runMethod("getStats", [&](lua_State* L) {
                callMethod(L, 0, 1);
                result = readNetLobbyServerStats(L, -1);
            });
            // clang-format on
        } catch (const std::exception& failure) {
            reportFailure(failure);
        }
        return result;
    }

    void release() noexcept override {
        if (isBound()) {
            try {
                // clang-format off
                runMethod("release", [&](lua_State* L) {
                    callMethod(L, 0, 0);
                });
                // clang-format on
            } catch (const std::exception& failure) {
                reportFailure(failure);
            }
        }
        finish();
    }

  private:
    [[nodiscard]] static haylen::net::LobbyServerClient::Stats readNetLobbyServerStats(lua_State* L, int index) {
        haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::net::LobbyServerClient::Stats result;
        haylen::lua::ContractValues::readField(L, table, "players", [&] { result.players = haylen::lua::Stack::read<std::uint32_t>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "lobbies", [&] { result.lobbies = haylen::lua::Stack::read<std::uint32_t>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "members", [&] { result.members = haylen::lua::Stack::read<std::uint32_t>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "relayedBytes", [&] { result.relayedBytes = haylen::lua::Stack::read<std::uint64_t>(L, -1); });
        return result;
    }
};

} // namespace haylen::lua::net
