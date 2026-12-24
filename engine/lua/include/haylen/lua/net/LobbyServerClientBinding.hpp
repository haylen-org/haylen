// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `be7184cee428cd54799299ff6f7771c9f66193199b21effd1963a708102041e6`.
#pragma once

#include <array>
#include <lua.hpp>
#include <memory>
#include <string>

#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/Reference.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/net/ScriptedPeerProvider.hpp"
#include "haylen/net/LobbyServerClient.hpp"
#include "haylen/net/PeerClient.hpp"

namespace haylen::lua::net {

// The client of the interface `haylen.net.LobbyServer` for scripts, a userdata whose methods call the functions of the object that the C++ layer handed over. A lobby server that `Lobbies` opened: the meeting place of the players of a game over the server peers that it is given, such as those of a WebSocket session for pages and of a UDP session for native apps. The network plugin serves it in every frame. The one who opened it lets it go once with `release`, which ends every lobby and the connections of its players.
class LobbyServerClientBinding final {
  public:
    static constexpr const char* kMetatable = "haylen.net.LobbyServer";

    // The methods of the client, which `lua::ContractClients::install` puts in its metatable.
    [[nodiscard]] static const luaL_Reg* getMethods() noexcept {
        static constexpr std::array<luaL_Reg, 4> methods{{
            {"addPeer", &addPeer},
            {"getStats", &getStats},
            {"release", &release},
            {nullptr, nullptr},
        }};
        return methods.data();
    }

  private:
    static int addPeer(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::net::LobbyServerClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto peer = readNetPeerObject(L, 2, storage);
            haylen::lua::ContractValues::handOver(L, 2, {}, "\"haylen.net.LobbyServer\", which took it in \"addPeer\"");
            client.addPeer(peer);
            return 0;
        });
        // clang-format on
    }

    static int getStats(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::net::LobbyServerClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto result = client.getStats();
            pushNetLobbyServerStats(L, result);
            return 1;
        });
        // clang-format on
    }

    static int release(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::net::LobbyServerClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            client.release();
            haylen::lua::ContractValues::endObject(L, 1);
            return 0;
        });
        // clang-format on
    }

    static void pushNetLobbyServerStats(lua_State* L, const haylen::net::LobbyServerClient::Stats& value) {
        lua_createtable(L, 0, 4);
        haylen::lua::Stack::push(L, value.players);
        lua_setfield(L, -2, "players");
        haylen::lua::Stack::push(L, value.lobbies);
        lua_setfield(L, -2, "lobbies");
        haylen::lua::Stack::push(L, value.members);
        lua_setfield(L, -2, "members");
        haylen::lua::Stack::push(L, value.relayedBytes);
        lua_setfield(L, -2, "relayedBytes");
    }

    [[nodiscard]] static haylen::net::PeerClient readNetPeerObject(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        HaylenObject object{};
        if (haylen::lua::ContractValues::testObject(L, index, "haylen.net.Peer", object)) {
            return haylen::net::PeerClient(object);
        }
        if (lua_istable(L, index)) {
            auto provider = std::make_unique<haylen::lua::net::ScriptedPeerProvider>();
            if (const std::string missing = provider->findMissing(L, index); !missing.empty()) {
                haylen::lua::ContractValues::refuseIncomplete(L, index, "haylen.net.Peer", missing);
            }
            provider->bindTable(haylen::lua::Reference(L, index));
            const HaylenObject made = provider->getProvidedObject();
            storage.keepProvider(std::move(provider));
            return haylen::net::PeerClient(made);
        }
        haylen::lua::ContractValues::refuseObject(L, index, "haylen.net.Peer");
        return haylen::net::PeerClient();
    }
};

} // namespace haylen::lua::net
