// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `43a521cb81e5f0e6120a639f47092cbc1e99542660d1c317b8dee125fbd13d2d`.
#pragma once

#include <array>
#include <cstddef>
#include <lua.hpp>
#include <span>

#include "haylen/core/ContractValues.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/net/KeyPair.hpp"
#include "haylen/net/PeerClient.hpp"
#include "haylen/net/SessionsClient.hpp"
#include "haylen/net/SocketsClient.hpp"

namespace haylen::lua::net {

// The client of the service `haylen.net.Sessions` for scripts, a userdata whose methods call the functions of the object that the C++ layer handed over. The sessions of players of the engine, which plugins open as a server, a client or a member. The network plugin reads and writes them in every frame, and the tools of the network measure their peers as those of the app. A field of the options that is 0 or empty takes the value that its documentation names, and each function fails with `invalid` for options out of their ranges and with `unsupported` where the platform lacks what the session needs.
class SessionsClientBinding final {
  public:
    static constexpr const char* kMetatable = "haylen.net.Sessions";

    // The methods of the client, which `lua::ContractClients::install` puts in its metatable.
    [[nodiscard]] static const luaL_Reg* getMethods() noexcept {
        static constexpr std::array<luaL_Reg, 7> methods{{
            {"makeKeyPair", &makeKeyPair},
            {"openUdp", &openUdp},
            {"openWebSocket", &openWebSocket},
            {"openWebRtc", &openWebRtc},
            {"openDirect", &openDirect},
            {"openWebTransport", &openWebTransport},
            {nullptr, nullptr},
        }};
        return methods.data();
    }

  private:
    static int makeKeyPair(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::net::SessionsClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto result = client.makeKeyPair();
            pushNetKeyPair(L, result);
            return 1;
        });
        // clang-format on
    }

    static int openUdp(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::net::SessionsClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto options = readNetSessionsUdpOptions(L, 2, storage);
            const auto result = client.openUdp(options);
            haylen::lua::ContractValues::pushObject(L, result.getObject(), "haylen.net.Session");
            return 1;
        });
        // clang-format on
    }

    static int openWebSocket(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::net::SessionsClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto options = readNetSessionsWebSocketOptions(L, 2, storage);
            const auto result = client.openWebSocket(options);
            haylen::lua::ContractValues::pushObject(L, result.getObject(), "haylen.net.Session");
            return 1;
        });
        // clang-format on
    }

    static int openWebRtc(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::net::SessionsClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto options = readNetSessionsWebRtcOptions(L, 2, storage);
            const auto result = client.openWebRtc(options);
            haylen::lua::ContractValues::pushObject(L, result.getObject(), "haylen.net.Session");
            return 1;
        });
        // clang-format on
    }

    static int openDirect(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::net::SessionsClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto options = readNetSessionsDirectOptions(L, 2, storage);
            const auto result = client.openDirect(options);
            haylen::lua::ContractValues::pushObject(L, result.getObject(), "haylen.net.Session");
            return 1;
        });
        // clang-format on
    }

    static int openWebTransport(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::net::SessionsClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto options = readNetSessionsWebTransportOptions(L, 2, storage);
            const auto result = client.openWebTransport(options);
            haylen::lua::ContractValues::pushObject(L, result.getObject(), "haylen.net.Session");
            return 1;
        });
        // clang-format on
    }

    static void pushNetKeyPair(lua_State* L, const haylen::net::KeyPair& value) {
        lua_createtable(L, 0, 2);
        haylen::lua::ContractValues::pushBytes(L, value.secretKey);
        lua_setfield(L, -2, "secretKey");
        haylen::lua::ContractValues::pushBytes(L, value.publicKey);
        lua_setfield(L, -2, "publicKey");
    }

    [[nodiscard]] static haylen::net::SessionsClient::DirectOptions readNetSessionsDirectOptions(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::net::SessionsClient::DirectOptions result;
        haylen::lua::ContractValues::readField(L, table, "role", [&] { result.role = haylen::lua::Stack::read<haylen::net::PeerClient::Role>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "player", [&] { result.player = haylen::lua::Stack::read<std::uint32_t>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "iceServers", [&] { result.iceServers = readNetSessionsIceServerList(L, -1, storage); });
        haylen::lua::ContractValues::readField(L, table, "localAddresses", [&] { result.localAddresses = haylen::lua::Stack::read<bool>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "maxMessageSize", [&] { result.maxMessageSize = haylen::lua::Stack::read<std::uint64_t>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "timeout", [&] { result.timeout = haylen::lua::Stack::read<double>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "signalTimeout", [&] { result.signalTimeout = haylen::lua::Stack::read<double>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "maxPacketsPerSecond", [&] { result.maxPacketsPerSecond = haylen::lua::Stack::read<double>(L, -1); });
        return result;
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

    [[nodiscard]] static haylen::net::SessionsClient::UdpOptions readNetSessionsUdpOptions(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::net::SessionsClient::UdpOptions result;
        haylen::lua::ContractValues::readField(L, table, "role", [&] { result.role = haylen::lua::Stack::read<haylen::net::PeerClient::Role>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "host", [&] { result.host = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, -1)); });
        haylen::lua::ContractValues::readField(L, table, "port", [&] { result.port = haylen::lua::Stack::read<std::uint32_t>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "maxMessageSize", [&] { result.maxMessageSize = haylen::lua::Stack::read<std::uint64_t>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "maxConnections", [&] { result.maxConnections = haylen::lua::Stack::read<std::uint32_t>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "timeout", [&] { result.timeout = haylen::lua::Stack::read<double>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "resumeWindow", [&] { result.resumeWindow = haylen::lua::Stack::read<double>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "secretKey", [&] { result.secretKey = haylen::lua::ContractValues::readBytes(L, -1, storage); });
        haylen::lua::ContractValues::readField(L, table, "serverKey", [&] { result.serverKey = haylen::lua::ContractValues::readBytes(L, -1, storage); });
        haylen::lua::ContractValues::readField(L, table, "tokenKey", [&] { result.tokenKey = haylen::lua::ContractValues::readBytes(L, -1, storage); });
        haylen::lua::ContractValues::readField(L, table, "serverName", [&] { result.serverName = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, -1)); });
        haylen::lua::ContractValues::readField(L, table, "token", [&] { result.token = haylen::lua::ContractValues::readBytes(L, -1, storage); });
        haylen::lua::ContractValues::readField(L, table, "maxHandshakesPerSecond", [&] { result.maxHandshakesPerSecond = haylen::lua::Stack::read<double>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "maxPacketsPerSecond", [&] { result.maxPacketsPerSecond = haylen::lua::Stack::read<double>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "ignoresStun", [&] { result.ignoresStun = haylen::lua::Stack::read<bool>(L, -1); });
        return result;
    }

    [[nodiscard]] static haylen::net::SessionsClient::WebRtcOptions readNetSessionsWebRtcOptions(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::net::SessionsClient::WebRtcOptions result;
        haylen::lua::ContractValues::readField(L, table, "role", [&] { result.role = haylen::lua::Stack::read<haylen::net::PeerClient::Role>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "player", [&] { result.player = haylen::lua::Stack::read<std::uint32_t>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "iceServers", [&] { result.iceServers = readNetSessionsIceServerList(L, -1, storage); });
        haylen::lua::ContractValues::readField(L, table, "localAddresses", [&] { result.localAddresses = haylen::lua::Stack::read<bool>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "signalTimeout", [&] { result.signalTimeout = haylen::lua::Stack::read<double>(L, -1); });
        return result;
    }

    [[nodiscard]] static haylen::net::SessionsClient::WebSocketOptions readNetSessionsWebSocketOptions(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::net::SessionsClient::WebSocketOptions result;
        haylen::lua::ContractValues::readField(L, table, "role", [&] { result.role = haylen::lua::Stack::read<haylen::net::PeerClient::Role>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "url", [&] { result.url = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, -1)); });
        haylen::lua::ContractValues::readField(L, table, "connectTimeout", [&] { result.connectTimeout = haylen::lua::Stack::read<float>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "host", [&] { result.host = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, -1)); });
        haylen::lua::ContractValues::readField(L, table, "port", [&] { result.port = haylen::lua::Stack::read<std::uint32_t>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "maxMessageSize", [&] { result.maxMessageSize = haylen::lua::Stack::read<std::uint64_t>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "maxConnections", [&] { result.maxConnections = haylen::lua::Stack::read<std::uint32_t>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "certificateFile", [&] { result.certificateFile = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, -1)); });
        haylen::lua::ContractValues::readField(L, table, "keyFile", [&] { result.keyFile = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, -1)); });
        haylen::lua::ContractValues::readField(L, table, "keepAlive", [&] { result.keepAlive = haylen::lua::Stack::read<float>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "resumeWindow", [&] { result.resumeWindow = haylen::lua::Stack::read<double>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "reconnect", [&] { result.reconnect = readNetSocketsReconnect(L, -1); });
        return result;
    }

    [[nodiscard]] static haylen::net::SessionsClient::WebTransportOptions readNetSessionsWebTransportOptions(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::net::SessionsClient::WebTransportOptions result;
        haylen::lua::ContractValues::readField(L, table, "role", [&] { result.role = haylen::lua::Stack::read<haylen::net::PeerClient::Role>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "url", [&] { result.url = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, -1)); });
        haylen::lua::ContractValues::readField(L, table, "serverCertificateHashes", [&] { result.serverCertificateHashes = readStringList(L, -1, storage); });
        haylen::lua::ContractValues::readField(L, table, "fallbackUrl", [&] { result.fallbackUrl = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, -1)); });
        haylen::lua::ContractValues::readField(L, table, "host", [&] { result.host = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, -1)); });
        haylen::lua::ContractValues::readField(L, table, "port", [&] { result.port = haylen::lua::Stack::read<std::uint32_t>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "maxMessageSize", [&] { result.maxMessageSize = haylen::lua::Stack::read<std::uint64_t>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "maxConnections", [&] { result.maxConnections = haylen::lua::Stack::read<std::uint32_t>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "certificateFile", [&] { result.certificateFile = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, -1)); });
        haylen::lua::ContractValues::readField(L, table, "keyFile", [&] { result.keyFile = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, -1)); });
        haylen::lua::ContractValues::readField(L, table, "developmentCertificate", [&] { result.developmentCertificate = haylen::lua::Stack::read<bool>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "keepAlive", [&] { result.keepAlive = haylen::lua::Stack::read<float>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "resumeWindow", [&] { result.resumeWindow = haylen::lua::Stack::read<double>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "reconnect", [&] { result.reconnect = readNetSocketsReconnect(L, -1); });
        return result;
    }

    [[nodiscard]] static haylen::net::SocketsClient::Reconnect readNetSocketsReconnect(lua_State* L, int index) {
        haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::net::SocketsClient::Reconnect result;
        haylen::lua::ContractValues::readField(L, table, "enabled", [&] { result.enabled = haylen::lua::Stack::read<bool>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "initialDelay", [&] { result.initialDelay = haylen::lua::Stack::read<float>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "maxDelay", [&] { result.maxDelay = haylen::lua::Stack::read<float>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "multiplier", [&] { result.multiplier = haylen::lua::Stack::read<float>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "jitter", [&] { result.jitter = haylen::lua::Stack::read<float>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "maxAttempts", [&] { result.maxAttempts = haylen::lua::Stack::read<std::int32_t>(L, -1); });
        return result;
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
