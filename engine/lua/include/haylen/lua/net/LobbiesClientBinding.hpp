// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `e22fb89dc8088d0763f3d0b7f0da8b2c6330d2fcec4610b41a7280b9e11189c8`.
#pragma once

#include <array>
#include <cstddef>
#include <lua.hpp>
#include <memory>
#include <span>
#include <string>

#include "haylen/core/ContractValues.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/Reference.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/net/ScriptedPeerProvider.hpp"
#include "haylen/net/LobbiesClient.hpp"
#include "haylen/net/PeerClient.hpp"
#include "haylen/net/SessionsClient.hpp"

namespace haylen::lua::net {

// The client of the service `haylen.net.Lobbies` for scripts, a userdata whose methods call the functions of the object that the C++ layer handed over. The lobbies that a game serves itself: the connection of a player to the lobby server of the engine, and that server. The lobbies of a connection answer in `Matchmakers` and `Transports` under its name, as those of a store do.
class LobbiesClientBinding final {
  public:
    static constexpr const char* kMetatable = "haylen.net.Lobbies";

    // The methods of the client, which `lua::ContractClients::install` puts in its metatable.
    [[nodiscard]] static const luaL_Reg* getMethods() noexcept {
        static constexpr std::array<luaL_Reg, 3> methods{{
            {"connect", &connect},
            {"openServer", &openServer},
            {nullptr, nullptr},
        }};
        return methods.data();
    }

  private:
    static int connect(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::net::LobbiesClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto name = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, 2));
            const auto peer = readNetPeerObject(L, 3, storage);
            const auto options = readNetLobbiesConnectOptions(L, 4, storage);
            haylen::lua::ContractValues::handOver(L, 3, {}, "\"haylen.net.Lobbies\", which took it in \"connect\"");
            const auto result = client.connect(name, peer, options);
            haylen::lua::ContractValues::pushObject(L, result.getObject(), "haylen.net.LobbyConnection");
            return 1;
        });
        // clang-format on
    }

    static int openServer(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::net::LobbiesClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto options = readNetLobbiesServerOptions(L, 2);
            const auto result = client.openServer(options);
            haylen::lua::ContractValues::pushObject(L, result.getObject(), "haylen.net.LobbyServer");
            return 1;
        });
        // clang-format on
    }

    [[nodiscard]] static haylen::net::LobbiesClient::ConnectOptions readNetLobbiesConnectOptions(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::net::LobbiesClient::ConnectOptions result;
        haylen::lua::ContractValues::readField(L, table, "playerName", [&] { result.playerName = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, -1)); });
        haylen::lua::ContractValues::readField(L, table, "relayedOnly", [&] { result.relayedOnly = haylen::lua::Stack::read<bool>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "iceServers", [&] { result.iceServers = readNetSessionsIceServerList(L, -1, storage); });
        haylen::lua::ContractValues::readField(L, table, "localAddresses", [&] { result.localAddresses = haylen::lua::Stack::read<bool>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "connectTimeout", [&] { result.connectTimeout = haylen::lua::Stack::read<double>(L, -1); });
        return result;
    }

    [[nodiscard]] static haylen::net::LobbiesClient::ServerOptions readNetLobbiesServerOptions(lua_State* L, int index) {
        haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::net::LobbiesClient::ServerOptions result;
        haylen::lua::ContractValues::readField(L, table, "maxLobbies", [&] { result.maxLobbies = haylen::lua::Stack::read<std::uint32_t>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "maxMembers", [&] { result.maxMembers = haylen::lua::Stack::read<std::uint32_t>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "maxLobbiesPerPlayer", [&] { result.maxLobbiesPerPlayer = haylen::lua::Stack::read<std::uint32_t>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "maxRequestsPerSecond", [&] { result.maxRequestsPerSecond = haylen::lua::Stack::read<double>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "maxBytesPerSecond", [&] { result.maxBytesPerSecond = haylen::lua::Stack::read<double>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "maxFailedJoinsPerMinute", [&] { result.maxFailedJoinsPerMinute = haylen::lua::Stack::read<double>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "maxAddressFailedJoinsPerMinute", [&] { result.maxAddressFailedJoinsPerMinute = haylen::lua::Stack::read<double>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "greetingTimeout", [&] { result.greetingTimeout = haylen::lua::Stack::read<double>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "resumeWindow", [&] { result.resumeWindow = haylen::lua::Stack::read<double>(L, -1); });
        return result;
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

    [[nodiscard]] static haylen::net::SessionsClient::IceServer readNetSessionsIceServer(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::net::SessionsClient::IceServer result;
        haylen::lua::ContractValues::readField(L, table, "urls", [&] { result.urls = readStringList(L, -1, storage); });
        haylen::lua::ContractValues::readField(L, table, "username", [&] { result.username = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, -1)); });
        haylen::lua::ContractValues::readField(L, table, "credential", [&] { result.credential = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, -1)); });
        return result;
    }

    [[nodiscard]] static std::span<const HaylenNetSessionsIceServer> readNetSessionsIceServerList(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        const auto count = static_cast<std::size_t>(luaL_len(L, table));
        const std::span<HaylenNetSessionsIceServer> items = storage.makeItems<HaylenNetSessionsIceServer>(count);
        const std::span<haylen::net::SessionsClient::IceServer> values = storage.makeItems<haylen::net::SessionsClient::IceServer>(count);
        for (std::size_t position = 0; position < count; ++position) {
            haylen::lua::ContractValues::readItem(L, table, position + 1, [&] { values[position] = readNetSessionsIceServer(L, -1, storage); });
            items[position] = haylen::net::SessionsClient::IceServer::toC(values[position]);
        }
        return items;
    }

    [[nodiscard]] static std::span<const HaylenString> readStringList(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        const auto count = static_cast<std::size_t>(luaL_len(L, table));
        const std::span<HaylenString> items = storage.makeItems<HaylenString>(count);
        for (std::size_t position = 0; position < count; ++position) {
            haylen::lua::ContractValues::readItem(L, table, position + 1, [&] { items[position] = haylen::core::ContractValues::toC(storage.keepText(haylen::lua::Stack::read<std::string_view>(L, -1))); });
        }
        return items;
    }
};

} // namespace haylen::lua::net
