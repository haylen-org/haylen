// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `3de3aac40c894f7932fbb878de3b12db5ab627cbd2c7ac3927a7c1880fce6cee`.
#pragma once

#include <cstddef>
#include <lua.hpp>
#include <memory>
#include <span>
#include <string>
#include <string_view>

#include "haylen/core/ContractValues.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/Reference.hpp"
#include "haylen/lua/ScriptedProvider.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/net/ScriptedLobbyConnectionProvider.hpp"
#include "haylen/lua/net/ScriptedLobbyServerProvider.hpp"
#include "haylen/net/LobbiesClient.hpp"
#include "haylen/net/LobbiesProvider.hpp"
#include "haylen/net/LobbyConnectionClient.hpp"
#include "haylen/net/LobbyServerClient.hpp"
#include "haylen/net/PeerClient.hpp"
#include "haylen/net/SessionsClient.hpp"

namespace haylen::lua::net {

// The provider of the service `haylen.net.Lobbies` that a Lua table gives, calling the method of the table with the name of each function. The lobbies that a game serves itself: the connection of a player to the lobby server of the engine, and that server. The lobbies of a connection answer in `Matchmakers` and `Transports` under its name, as those of a store do.
class ScriptedLobbiesProvider final : public haylen::net::LobbiesProvider, public haylen::lua::ScriptedProvider {
  public:
    ScriptedLobbiesProvider() noexcept : ScriptedProvider(kName) {}

    static constexpr std::string_view kName = "haylen.net.Lobbies";

    [[nodiscard]] HaylenObject getProvidedObject() noexcept override {
        return getObject();
    }

    [[nodiscard]] HaylenObject* findProvidedInner() noexcept override {
        return &getInnerObject();
    }

    [[nodiscard]] std::string findMissing(lua_State* L, int index) const override {
        return nameMissing(L, index, {"connect", "openServer"});
    }

    [[nodiscard]] haylen::net::LobbyConnectionClient connect(std::string_view name, haylen::net::PeerClient peer, const haylen::net::LobbiesClient::ConnectOptions& options) override {
        haylen::net::LobbyConnectionClient result{};
        // clang-format off
        runMethod("connect", [&](lua_State* L) {
            haylen::lua::Stack::push(L, name);
            haylen::lua::ContractValues::pushObject(L, peer.getObject(), "haylen.net.Peer");
            pushNetLobbiesConnectOptions(L, options);
            callMethod(L, 3, 1);
            result = readNetLobbyConnectionObject(L, -1, objects);
            haylen::lua::ContractValues::handOver(L, -1, {}, "the caller of \"connect\" of \"haylen.net.Lobbies\", which the function returned it to");
        });
        // clang-format on
        return result;
    }

    [[nodiscard]] haylen::net::LobbyServerClient openServer(const haylen::net::LobbiesClient::ServerOptions& options) override {
        haylen::net::LobbyServerClient result{};
        // clang-format off
        runMethod("openServer", [&](lua_State* L) {
            pushNetLobbiesServerOptions(L, options);
            callMethod(L, 1, 1);
            result = readNetLobbyServerObject(L, -1, objects);
            haylen::lua::ContractValues::handOver(L, -1, {}, "the caller of \"openServer\" of \"haylen.net.Lobbies\", which the function returned it to");
        });
        // clang-format on
        return result;
    }

  protected:
    void unbindObjects() noexcept override {
        objects.unbindProviders();
    }

  private:
    static void pushNetLobbiesConnectOptions(lua_State* L, const haylen::net::LobbiesClient::ConnectOptions& value) {
        lua_createtable(L, 0, 5);
        haylen::lua::Stack::push(L, value.playerName);
        lua_setfield(L, -2, "playerName");
        haylen::lua::Stack::push(L, value.relayedOnly);
        lua_setfield(L, -2, "relayedOnly");
        pushNetSessionsIceServerList(L, value.iceServers);
        lua_setfield(L, -2, "iceServers");
        haylen::lua::Stack::push(L, value.localAddresses);
        lua_setfield(L, -2, "localAddresses");
        haylen::lua::Stack::push(L, value.connectTimeout);
        lua_setfield(L, -2, "connectTimeout");
    }

    static void pushNetLobbiesServerOptions(lua_State* L, const haylen::net::LobbiesClient::ServerOptions& value) {
        lua_createtable(L, 0, 9);
        haylen::lua::Stack::push(L, value.maxLobbies);
        lua_setfield(L, -2, "maxLobbies");
        haylen::lua::Stack::push(L, value.maxMembers);
        lua_setfield(L, -2, "maxMembers");
        haylen::lua::Stack::push(L, value.maxLobbiesPerPlayer);
        lua_setfield(L, -2, "maxLobbiesPerPlayer");
        haylen::lua::Stack::push(L, value.maxRequestsPerSecond);
        lua_setfield(L, -2, "maxRequestsPerSecond");
        haylen::lua::Stack::push(L, value.maxBytesPerSecond);
        lua_setfield(L, -2, "maxBytesPerSecond");
        haylen::lua::Stack::push(L, value.maxFailedJoinsPerMinute);
        lua_setfield(L, -2, "maxFailedJoinsPerMinute");
        haylen::lua::Stack::push(L, value.maxAddressFailedJoinsPerMinute);
        lua_setfield(L, -2, "maxAddressFailedJoinsPerMinute");
        haylen::lua::Stack::push(L, value.greetingTimeout);
        lua_setfield(L, -2, "greetingTimeout");
        haylen::lua::Stack::push(L, value.resumeWindow);
        lua_setfield(L, -2, "resumeWindow");
    }

    static void pushNetSessionsIceServer(lua_State* L, const haylen::net::SessionsClient::IceServer& value) {
        lua_createtable(L, 0, 3);
        pushStringList(L, value.urls);
        lua_setfield(L, -2, "urls");
        haylen::lua::Stack::push(L, value.username);
        lua_setfield(L, -2, "username");
        haylen::lua::Stack::push(L, value.credential);
        lua_setfield(L, -2, "credential");
    }

    static void pushNetSessionsIceServerList(lua_State* L, std::span<const HaylenNetSessionsIceServer> items) {
        lua_createtable(L, static_cast<int>(items.size()), 0);
        for (std::size_t position = 0; position < items.size(); ++position) {
            pushNetSessionsIceServer(L, haylen::net::SessionsClient::IceServer::fromC(items[position]));
            lua_rawseti(L, -2, static_cast<lua_Integer>(position + 1));
        }
    }

    static void pushStringList(lua_State* L, std::span<const HaylenString> items) {
        lua_createtable(L, static_cast<int>(items.size()), 0);
        for (std::size_t position = 0; position < items.size(); ++position) {
            haylen::lua::Stack::push(L, haylen::core::ContractValues::fromC(items[position]));
            lua_rawseti(L, -2, static_cast<lua_Integer>(position + 1));
        }
    }

    [[nodiscard]] static haylen::net::LobbyConnectionClient readNetLobbyConnectionObject(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        HaylenObject object{};
        if (haylen::lua::ContractValues::testObject(L, index, "haylen.net.LobbyConnection", object)) {
            return haylen::net::LobbyConnectionClient(object);
        }
        if (lua_istable(L, index)) {
            auto provider = std::make_unique<haylen::lua::net::ScriptedLobbyConnectionProvider>();
            if (const std::string missing = provider->findMissing(L, index); !missing.empty()) {
                haylen::lua::ContractValues::refuseIncomplete(L, index, "haylen.net.LobbyConnection", missing);
            }
            provider->bindTable(haylen::lua::Reference(L, index));
            const HaylenObject made = provider->getProvidedObject();
            storage.keepUntilRelease(std::move(provider));
            return haylen::net::LobbyConnectionClient(made);
        }
        haylen::lua::ContractValues::refuseObject(L, index, "haylen.net.LobbyConnection");
        return haylen::net::LobbyConnectionClient();
    }

    [[nodiscard]] static haylen::net::LobbyServerClient readNetLobbyServerObject(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        HaylenObject object{};
        if (haylen::lua::ContractValues::testObject(L, index, "haylen.net.LobbyServer", object)) {
            return haylen::net::LobbyServerClient(object);
        }
        if (lua_istable(L, index)) {
            auto provider = std::make_unique<haylen::lua::net::ScriptedLobbyServerProvider>();
            if (const std::string missing = provider->findMissing(L, index); !missing.empty()) {
                haylen::lua::ContractValues::refuseIncomplete(L, index, "haylen.net.LobbyServer", missing);
            }
            provider->bindTable(haylen::lua::Reference(L, index));
            const HaylenObject made = provider->getProvidedObject();
            storage.keepUntilRelease(std::move(provider));
            return haylen::net::LobbyServerClient(made);
        }
        haylen::lua::ContractValues::refuseObject(L, index, "haylen.net.LobbyServer");
        return haylen::net::LobbyServerClient();
    }

    haylen::lua::ContractValues::Storage objects;
};

} // namespace haylen::lua::net
