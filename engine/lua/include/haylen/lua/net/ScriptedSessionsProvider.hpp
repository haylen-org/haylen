// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `fd08f9164881dd4a94a6182bef23d203f6a2aabdca8330a6b3aea35281f5f291`.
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
#include "haylen/lua/net/ScriptedSessionProvider.hpp"
#include "haylen/net/KeyPair.hpp"
#include "haylen/net/SessionClient.hpp"
#include "haylen/net/SessionsClient.hpp"
#include "haylen/net/SessionsProvider.hpp"
#include "haylen/net/SocketsClient.hpp"

namespace haylen::lua::net {

// The provider of the service `haylen.net.Sessions` that a Lua table gives, calling the method of the table with the name of each function. The sessions of players of the engine, which plugins open as a server, a client or a member. The network plugin reads and writes them in every frame, and the tools of the network measure their peers as those of the app. A field of the options that is 0 or empty takes the value that its documentation names, and each function fails with `invalid` for options out of their ranges and with `unsupported` where the platform lacks what the session needs.
class ScriptedSessionsProvider final : public haylen::net::SessionsProvider, public haylen::lua::ScriptedProvider {
  public:
    ScriptedSessionsProvider() noexcept : ScriptedProvider(kName) {}

    static constexpr std::string_view kName = "haylen.net.Sessions";

    [[nodiscard]] HaylenObject getProvidedObject() noexcept override {
        return getObject();
    }

    [[nodiscard]] HaylenObject* findProvidedInner() noexcept override {
        return &getInnerObject();
    }

    [[nodiscard]] std::string findMissing(lua_State* L, int index) const override {
        return nameMissing(L, index, {"makeKeyPair", "openUdp", "openWebSocket", "openWebRtc", "openDirect", "openWebTransport"});
    }

    [[nodiscard]] haylen::net::KeyPair makeKeyPair() override {
        results.clear();
        haylen::net::KeyPair result{};
        // clang-format off
        runMethod("makeKeyPair", [&](lua_State* L) {
            callMethod(L, 0, 1);
            result = readNetKeyPair(L, -1, results);
        });
        // clang-format on
        return result;
    }

    [[nodiscard]] haylen::net::SessionClient openUdp(const haylen::net::SessionsClient::UdpOptions& options) override {
        haylen::net::SessionClient result{};
        // clang-format off
        runMethod("openUdp", [&](lua_State* L) {
            pushNetSessionsUdpOptions(L, options);
            callMethod(L, 1, 1);
            result = readNetSessionObject(L, -1, objects);
            haylen::lua::ContractValues::handOver(L, -1, {}, "the caller of \"openUdp\" of \"haylen.net.Sessions\", which the function returned it to");
        });
        // clang-format on
        return result;
    }

    [[nodiscard]] haylen::net::SessionClient openWebSocket(const haylen::net::SessionsClient::WebSocketOptions& options) override {
        haylen::net::SessionClient result{};
        // clang-format off
        runMethod("openWebSocket", [&](lua_State* L) {
            pushNetSessionsWebSocketOptions(L, options);
            callMethod(L, 1, 1);
            result = readNetSessionObject(L, -1, objects);
            haylen::lua::ContractValues::handOver(L, -1, {}, "the caller of \"openWebSocket\" of \"haylen.net.Sessions\", which the function returned it to");
        });
        // clang-format on
        return result;
    }

    [[nodiscard]] haylen::net::SessionClient openWebRtc(const haylen::net::SessionsClient::WebRtcOptions& options) override {
        haylen::net::SessionClient result{};
        // clang-format off
        runMethod("openWebRtc", [&](lua_State* L) {
            pushNetSessionsWebRtcOptions(L, options);
            callMethod(L, 1, 1);
            result = readNetSessionObject(L, -1, objects);
            haylen::lua::ContractValues::handOver(L, -1, {}, "the caller of \"openWebRtc\" of \"haylen.net.Sessions\", which the function returned it to");
        });
        // clang-format on
        return result;
    }

    [[nodiscard]] haylen::net::SessionClient openDirect(const haylen::net::SessionsClient::DirectOptions& options) override {
        haylen::net::SessionClient result{};
        // clang-format off
        runMethod("openDirect", [&](lua_State* L) {
            pushNetSessionsDirectOptions(L, options);
            callMethod(L, 1, 1);
            result = readNetSessionObject(L, -1, objects);
            haylen::lua::ContractValues::handOver(L, -1, {}, "the caller of \"openDirect\" of \"haylen.net.Sessions\", which the function returned it to");
        });
        // clang-format on
        return result;
    }

    [[nodiscard]] haylen::net::SessionClient openWebTransport(const haylen::net::SessionsClient::WebTransportOptions& options) override {
        haylen::net::SessionClient result{};
        // clang-format off
        runMethod("openWebTransport", [&](lua_State* L) {
            pushNetSessionsWebTransportOptions(L, options);
            callMethod(L, 1, 1);
            result = readNetSessionObject(L, -1, objects);
            haylen::lua::ContractValues::handOver(L, -1, {}, "the caller of \"openWebTransport\" of \"haylen.net.Sessions\", which the function returned it to");
        });
        // clang-format on
        return result;
    }

  protected:
    void unbindObjects() noexcept override {
        objects.unbindProviders();
    }

  private:
    static void pushNetSessionsDirectOptions(lua_State* L, const haylen::net::SessionsClient::DirectOptions& value) {
        lua_createtable(L, 0, 8);
        haylen::lua::Stack::push(L, value.role);
        lua_setfield(L, -2, "role");
        haylen::lua::Stack::push(L, value.player);
        lua_setfield(L, -2, "player");
        pushNetSessionsIceServerList(L, value.iceServers);
        lua_setfield(L, -2, "iceServers");
        haylen::lua::Stack::push(L, value.localAddresses);
        lua_setfield(L, -2, "localAddresses");
        haylen::lua::Stack::push(L, value.maxMessageSize);
        lua_setfield(L, -2, "maxMessageSize");
        haylen::lua::Stack::push(L, value.timeout);
        lua_setfield(L, -2, "timeout");
        haylen::lua::Stack::push(L, value.signalTimeout);
        lua_setfield(L, -2, "signalTimeout");
        haylen::lua::Stack::push(L, value.maxPacketsPerSecond);
        lua_setfield(L, -2, "maxPacketsPerSecond");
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

    static void pushNetSessionsUdpOptions(lua_State* L, const haylen::net::SessionsClient::UdpOptions& value) {
        lua_createtable(L, 0, 15);
        haylen::lua::Stack::push(L, value.role);
        lua_setfield(L, -2, "role");
        haylen::lua::Stack::push(L, value.host);
        lua_setfield(L, -2, "host");
        haylen::lua::Stack::push(L, value.port);
        lua_setfield(L, -2, "port");
        haylen::lua::Stack::push(L, value.maxMessageSize);
        lua_setfield(L, -2, "maxMessageSize");
        haylen::lua::Stack::push(L, value.maxConnections);
        lua_setfield(L, -2, "maxConnections");
        haylen::lua::Stack::push(L, value.timeout);
        lua_setfield(L, -2, "timeout");
        haylen::lua::Stack::push(L, value.resumeWindow);
        lua_setfield(L, -2, "resumeWindow");
        haylen::lua::ContractValues::pushBytes(L, value.secretKey);
        lua_setfield(L, -2, "secretKey");
        haylen::lua::ContractValues::pushBytes(L, value.serverKey);
        lua_setfield(L, -2, "serverKey");
        haylen::lua::ContractValues::pushBytes(L, value.tokenKey);
        lua_setfield(L, -2, "tokenKey");
        haylen::lua::Stack::push(L, value.serverName);
        lua_setfield(L, -2, "serverName");
        haylen::lua::ContractValues::pushBytes(L, value.token);
        lua_setfield(L, -2, "token");
        haylen::lua::Stack::push(L, value.maxHandshakesPerSecond);
        lua_setfield(L, -2, "maxHandshakesPerSecond");
        haylen::lua::Stack::push(L, value.maxPacketsPerSecond);
        lua_setfield(L, -2, "maxPacketsPerSecond");
        haylen::lua::Stack::push(L, value.ignoresStun);
        lua_setfield(L, -2, "ignoresStun");
    }

    static void pushNetSessionsWebRtcOptions(lua_State* L, const haylen::net::SessionsClient::WebRtcOptions& value) {
        lua_createtable(L, 0, 5);
        haylen::lua::Stack::push(L, value.role);
        lua_setfield(L, -2, "role");
        haylen::lua::Stack::push(L, value.player);
        lua_setfield(L, -2, "player");
        pushNetSessionsIceServerList(L, value.iceServers);
        lua_setfield(L, -2, "iceServers");
        haylen::lua::Stack::push(L, value.localAddresses);
        lua_setfield(L, -2, "localAddresses");
        haylen::lua::Stack::push(L, value.signalTimeout);
        lua_setfield(L, -2, "signalTimeout");
    }

    static void pushNetSessionsWebSocketOptions(lua_State* L, const haylen::net::SessionsClient::WebSocketOptions& value) {
        lua_createtable(L, 0, 12);
        haylen::lua::Stack::push(L, value.role);
        lua_setfield(L, -2, "role");
        haylen::lua::Stack::push(L, value.url);
        lua_setfield(L, -2, "url");
        haylen::lua::Stack::push(L, value.connectTimeout);
        lua_setfield(L, -2, "connectTimeout");
        haylen::lua::Stack::push(L, value.host);
        lua_setfield(L, -2, "host");
        haylen::lua::Stack::push(L, value.port);
        lua_setfield(L, -2, "port");
        haylen::lua::Stack::push(L, value.maxMessageSize);
        lua_setfield(L, -2, "maxMessageSize");
        haylen::lua::Stack::push(L, value.maxConnections);
        lua_setfield(L, -2, "maxConnections");
        haylen::lua::Stack::push(L, value.certificateFile);
        lua_setfield(L, -2, "certificateFile");
        haylen::lua::Stack::push(L, value.keyFile);
        lua_setfield(L, -2, "keyFile");
        haylen::lua::Stack::push(L, value.keepAlive);
        lua_setfield(L, -2, "keepAlive");
        haylen::lua::Stack::push(L, value.resumeWindow);
        lua_setfield(L, -2, "resumeWindow");
        pushNetSocketsReconnect(L, value.reconnect);
        lua_setfield(L, -2, "reconnect");
    }

    static void pushNetSessionsWebTransportOptions(lua_State* L, const haylen::net::SessionsClient::WebTransportOptions& value) {
        lua_createtable(L, 0, 14);
        haylen::lua::Stack::push(L, value.role);
        lua_setfield(L, -2, "role");
        haylen::lua::Stack::push(L, value.url);
        lua_setfield(L, -2, "url");
        pushStringList(L, value.serverCertificateHashes);
        lua_setfield(L, -2, "serverCertificateHashes");
        haylen::lua::Stack::push(L, value.fallbackUrl);
        lua_setfield(L, -2, "fallbackUrl");
        haylen::lua::Stack::push(L, value.host);
        lua_setfield(L, -2, "host");
        haylen::lua::Stack::push(L, value.port);
        lua_setfield(L, -2, "port");
        haylen::lua::Stack::push(L, value.maxMessageSize);
        lua_setfield(L, -2, "maxMessageSize");
        haylen::lua::Stack::push(L, value.maxConnections);
        lua_setfield(L, -2, "maxConnections");
        haylen::lua::Stack::push(L, value.certificateFile);
        lua_setfield(L, -2, "certificateFile");
        haylen::lua::Stack::push(L, value.keyFile);
        lua_setfield(L, -2, "keyFile");
        haylen::lua::Stack::push(L, value.developmentCertificate);
        lua_setfield(L, -2, "developmentCertificate");
        haylen::lua::Stack::push(L, value.keepAlive);
        lua_setfield(L, -2, "keepAlive");
        haylen::lua::Stack::push(L, value.resumeWindow);
        lua_setfield(L, -2, "resumeWindow");
        pushNetSocketsReconnect(L, value.reconnect);
        lua_setfield(L, -2, "reconnect");
    }

    static void pushNetSocketsReconnect(lua_State* L, const haylen::net::SocketsClient::Reconnect& value) {
        lua_createtable(L, 0, 6);
        haylen::lua::Stack::push(L, value.enabled);
        lua_setfield(L, -2, "enabled");
        haylen::lua::Stack::push(L, value.initialDelay);
        lua_setfield(L, -2, "initialDelay");
        haylen::lua::Stack::push(L, value.maxDelay);
        lua_setfield(L, -2, "maxDelay");
        haylen::lua::Stack::push(L, value.multiplier);
        lua_setfield(L, -2, "multiplier");
        haylen::lua::Stack::push(L, value.jitter);
        lua_setfield(L, -2, "jitter");
        haylen::lua::Stack::push(L, value.maxAttempts);
        lua_setfield(L, -2, "maxAttempts");
    }

    static void pushStringList(lua_State* L, std::span<const HaylenString> items) {
        lua_createtable(L, static_cast<int>(items.size()), 0);
        for (std::size_t position = 0; position < items.size(); ++position) {
            haylen::lua::Stack::push(L, haylen::core::ContractValues::fromC(items[position]));
            lua_rawseti(L, -2, static_cast<lua_Integer>(position + 1));
        }
    }

    [[nodiscard]] static haylen::net::KeyPair readNetKeyPair(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::net::KeyPair result;
        haylen::lua::ContractValues::readField(L, table, "secretKey", [&] { result.secretKey = haylen::lua::ContractValues::readBytes(L, -1, storage); });
        haylen::lua::ContractValues::readField(L, table, "publicKey", [&] { result.publicKey = haylen::lua::ContractValues::readBytes(L, -1, storage); });
        return result;
    }

    [[nodiscard]] static haylen::net::SessionClient readNetSessionObject(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        HaylenObject object{};
        if (haylen::lua::ContractValues::testObject(L, index, "haylen.net.Session", object)) {
            return haylen::net::SessionClient(object);
        }
        if (lua_istable(L, index)) {
            auto provider = std::make_unique<haylen::lua::net::ScriptedSessionProvider>();
            if (const std::string missing = provider->findMissing(L, index); !missing.empty()) {
                haylen::lua::ContractValues::refuseIncomplete(L, index, "haylen.net.Session", missing);
            }
            provider->bindTable(haylen::lua::Reference(L, index));
            const HaylenObject made = provider->getProvidedObject();
            storage.keepUntilRelease(std::move(provider));
            return haylen::net::SessionClient(made);
        }
        haylen::lua::ContractValues::refuseObject(L, index, "haylen.net.Session");
        return haylen::net::SessionClient();
    }

    haylen::lua::ContractValues::Storage results;
    haylen::lua::ContractValues::Storage objects;
};

} // namespace haylen::lua::net
