// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `b741e02109f0fb861b80c70804607740c94e43047e87675ce647dc1739a39734`.
#pragma once

#include <array>
#include <cstddef>
#include <lua.hpp>
#include <span>

#include "haylen/core/ContractStruct.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/net/SocketClient.hpp"
#include "haylen/net/SocketsClient.hpp"
#include "haylen/net/UdpSocketClient.hpp"
#include "haylen/net/WebSocketClient.hpp"

namespace haylen::lua::net {

// The client of the service `haylen.net.Sockets` for scripts, a userdata whose methods call the functions of the object that the C++ layer handed over. The sockets of one engine, which plugins open too: WebSockets, TCP connections and UDP sockets, whose events arrive at the start of a frame and which end when the app stops. They connect on the event loop of the engine, or through `haylen.platform.WebSockets` and `haylen.platform.Sockets` where a platform brings its own. The page of a browser has WebSockets alone, so every TCP connection and UDP socket fails there with a sentence that says so and closes. A field of the options that is 0 or empty takes the value that its documentation names.
class SocketsClientBinding final {
  public:
    static constexpr const char* kMetatable = "haylen.net.Sockets";

    // The methods of the client, which `lua::ContractClients::install` puts in its metatable.
    [[nodiscard]] static const luaL_Reg* getMethods() noexcept {
        static constexpr std::array<luaL_Reg, 5> methods{{
            {"connectWebSocket", &connectWebSocket},
            {"connectSocket", &connectSocket},
            {"openUdpSocket", &openUdpSocket},
            {"getOpenSocketCount", &getOpenSocketCount},
            {nullptr, nullptr},
        }};
        return methods.data();
    }

  private:
    static int connectWebSocket(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::net::SocketsClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto url = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, 2));
            const auto options = readNetSocketsWebSocketOptions(L, 3, storage);
            const auto events = haylen::lua::ContractValues::readCallback(L, 4, &pushCNetWebSocketEvent, storage);
            storage.handCallbacks();
            const auto result = client.connectWebSocket(url, options, events);
            haylen::lua::ContractValues::pushObject(L, result.getObject(), "haylen.net.WebSocket");
            return 1;
        });
        // clang-format on
    }

    static int connectSocket(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::net::SocketsClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto host = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, 2));
            const auto port = haylen::lua::Stack::read<std::uint32_t>(L, 3);
            const auto options = readNetSocketsSocketOptions(L, 4);
            const auto events = haylen::lua::ContractValues::readCallback(L, 5, &pushCNetSocketEvent, storage);
            storage.handCallbacks();
            const auto result = client.connectSocket(host, port, options, events);
            haylen::lua::ContractValues::pushObject(L, result.getObject(), "haylen.net.Socket");
            return 1;
        });
        // clang-format on
    }

    static int openUdpSocket(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::net::SocketsClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto options = readNetSocketsUdpSocketOptions(L, 2, storage);
            const auto events = haylen::lua::ContractValues::readCallback(L, 3, &pushCNetUdpSocketEvent, storage);
            storage.handCallbacks();
            const auto result = client.openUdpSocket(options, events);
            haylen::lua::ContractValues::pushObject(L, result.getObject(), "haylen.net.UdpSocket");
            return 1;
        });
        // clang-format on
    }

    static int getOpenSocketCount(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::net::SocketsClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto result = client.getOpenSocketCount();
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    static void pushCNetSocketEvent(lua_State* L, const void* value) {
        pushNetSocketEvent(L, haylen::core::ContractStruct::read<haylen::net::SocketClient::Event>(value));
    }

    static void pushCNetUdpSocketEvent(lua_State* L, const void* value) {
        pushNetUdpSocketEvent(L, haylen::core::ContractStruct::read<haylen::net::UdpSocketClient::Event>(value));
    }

    static void pushCNetWebSocketEvent(lua_State* L, const void* value) {
        pushNetWebSocketEvent(L, haylen::core::ContractStruct::read<haylen::net::WebSocketClient::Event>(value));
    }

    static void pushNetSocketEvent(lua_State* L, const haylen::net::SocketClient::Event& value) {
        lua_createtable(L, 0, 4);
        haylen::lua::Stack::push(L, value.kind);
        lua_setfield(L, -2, "kind");
        haylen::lua::ContractValues::pushBytes(L, value.data);
        lua_setfield(L, -2, "data");
        haylen::lua::Stack::push(L, value.code);
        lua_setfield(L, -2, "code");
        haylen::lua::Stack::push(L, value.message);
        lua_setfield(L, -2, "message");
    }

    static void pushNetUdpSocketEvent(lua_State* L, const haylen::net::UdpSocketClient::Event& value) {
        lua_createtable(L, 0, 6);
        haylen::lua::Stack::push(L, value.kind);
        lua_setfield(L, -2, "kind");
        haylen::lua::ContractValues::pushBytes(L, value.data);
        lua_setfield(L, -2, "data");
        haylen::lua::Stack::push(L, value.host);
        lua_setfield(L, -2, "host");
        haylen::lua::Stack::push(L, value.port);
        lua_setfield(L, -2, "port");
        haylen::lua::Stack::push(L, value.code);
        lua_setfield(L, -2, "code");
        haylen::lua::Stack::push(L, value.message);
        lua_setfield(L, -2, "message");
    }

    static void pushNetWebSocketEvent(lua_State* L, const haylen::net::WebSocketClient::Event& value) {
        lua_createtable(L, 0, 9);
        haylen::lua::Stack::push(L, value.kind);
        lua_setfield(L, -2, "kind");
        haylen::lua::ContractValues::pushBytes(L, value.data);
        lua_setfield(L, -2, "data");
        haylen::lua::Stack::push(L, value.messageKind);
        lua_setfield(L, -2, "messageKind");
        haylen::lua::Stack::push(L, value.code);
        lua_setfield(L, -2, "code");
        haylen::lua::Stack::push(L, value.message);
        lua_setfield(L, -2, "message");
        haylen::lua::Stack::push(L, value.closeCode);
        lua_setfield(L, -2, "closeCode");
        haylen::lua::Stack::push(L, value.protocol);
        lua_setfield(L, -2, "protocol");
        haylen::lua::Stack::push(L, value.attempt);
        lua_setfield(L, -2, "attempt");
        haylen::lua::Stack::push(L, value.delay);
        lua_setfield(L, -2, "delay");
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

    [[nodiscard]] static haylen::net::SocketsClient::SocketOptions readNetSocketsSocketOptions(lua_State* L, int index) {
        haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::net::SocketsClient::SocketOptions result;
        haylen::lua::ContractValues::readField(L, table, "security", [&] { result.security = haylen::lua::Stack::read<haylen::net::SocketClient::Security>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "connectTimeout", [&] { result.connectTimeout = haylen::lua::Stack::read<float>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "noDelay", [&] { result.noDelay = haylen::lua::Stack::read<bool>(L, -1); });
        return result;
    }

    [[nodiscard]] static haylen::net::SocketsClient::UdpSocketOptions readNetSocketsUdpSocketOptions(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::net::SocketsClient::UdpSocketOptions result;
        haylen::lua::ContractValues::readField(L, table, "host", [&] { result.host = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, -1)); });
        haylen::lua::ContractValues::readField(L, table, "port", [&] { result.port = haylen::lua::Stack::read<std::uint32_t>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "broadcast", [&] { result.broadcast = haylen::lua::Stack::read<bool>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "receiveBuffer", [&] { result.receiveBuffer = haylen::lua::Stack::read<std::uint32_t>(L, -1); });
        return result;
    }

    [[nodiscard]] static haylen::net::SocketsClient::WebSocketOptions readNetSocketsWebSocketOptions(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::net::SocketsClient::WebSocketOptions result;
        haylen::lua::ContractValues::readField(L, table, "protocols", [&] { result.protocols = readStringList(L, -1, storage); });
        haylen::lua::ContractValues::readField(L, table, "maxMessageSize", [&] { result.maxMessageSize = haylen::lua::Stack::read<std::uint64_t>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "connectTimeout", [&] { result.connectTimeout = haylen::lua::Stack::read<float>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "reconnect", [&] { result.reconnect = readNetSocketsReconnect(L, -1); });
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
