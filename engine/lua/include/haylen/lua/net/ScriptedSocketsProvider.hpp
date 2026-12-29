// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `80ae3986194669386dfca542f83ed1094cced8ea702314bd1c25498335de262d`.
#pragma once

#include <cstddef>
#include <exception>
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
#include "haylen/lua/net/ScriptedSocketProvider.hpp"
#include "haylen/lua/net/ScriptedUdpSocketProvider.hpp"
#include "haylen/lua/net/ScriptedWebSocketProvider.hpp"
#include "haylen/net/FailureCode.hpp"
#include "haylen/net/SocketClient.hpp"
#include "haylen/net/SocketsClient.hpp"
#include "haylen/net/SocketsProvider.hpp"
#include "haylen/net/UdpSocketClient.hpp"
#include "haylen/net/WebSocketClient.hpp"

namespace haylen::lua::net {

// The provider of the service `haylen.net.Sockets` that a Lua table gives, calling the method of the table with the name of each function. The sockets of one engine, which plugins open too: WebSockets, TCP connections and UDP sockets, whose events arrive at the start of a frame and which end when the app stops. They connect on the event loop of the engine, or through `haylen.platform.WebSockets` and `haylen.platform.Sockets` where a platform brings its own. The page of a browser has WebSockets alone, so every TCP connection and UDP socket fails there with a sentence that says so and closes. A field of the options that is 0 or empty takes the value that its documentation names.
class ScriptedSocketsProvider final : public haylen::net::SocketsProvider, public haylen::lua::ScriptedProvider {
  public:
    ScriptedSocketsProvider() noexcept : ScriptedProvider(kName) {}

    static constexpr std::string_view kName = "haylen.net.Sockets";

    [[nodiscard]] HaylenObject getProvidedObject() noexcept override {
        return getObject();
    }

    [[nodiscard]] HaylenObject* findProvidedInner() noexcept override {
        return &getInnerObject();
    }

    [[nodiscard]] std::string findMissing(lua_State* L, int index) const override {
        return nameMissing(L, index, {"connectWebSocket", "connectSocket", "openUdpSocket", "getOpenSocketCount"});
    }

    [[nodiscard]] haylen::net::WebSocketClient connectWebSocket(std::string_view url, const haylen::net::SocketsClient::WebSocketOptions& options, HaylenCallback events) override {
        haylen::net::WebSocketClient result{};
        // clang-format off
        runMethod("connectWebSocket", [&](lua_State* L) {
            haylen::lua::Stack::push(L, url);
            pushNetSocketsWebSocketOptions(L, options);
            haylen::lua::ContractValues::pushCallback(L, events, &callNetWebSocketEvent);
            callMethod(L, 3, 1);
            result = readNetWebSocketObject(L, -1, objects);
            haylen::lua::ContractValues::handOver(L, -1, {}, "the caller of \"connectWebSocket\" of \"haylen.net.Sockets\", which the function returned it to");
        });
        // clang-format on
        return result;
    }

    [[nodiscard]] haylen::net::SocketClient connectSocket(std::string_view host, std::uint32_t port, const haylen::net::SocketsClient::SocketOptions& options, HaylenCallback events) override {
        haylen::net::SocketClient result{};
        // clang-format off
        runMethod("connectSocket", [&](lua_State* L) {
            haylen::lua::Stack::push(L, host);
            haylen::lua::Stack::push(L, port);
            pushNetSocketsSocketOptions(L, options);
            haylen::lua::ContractValues::pushCallback(L, events, &callNetSocketEvent);
            callMethod(L, 4, 1);
            result = readNetSocketObject(L, -1, objects);
            haylen::lua::ContractValues::handOver(L, -1, {}, "the caller of \"connectSocket\" of \"haylen.net.Sockets\", which the function returned it to");
        });
        // clang-format on
        return result;
    }

    [[nodiscard]] haylen::net::UdpSocketClient openUdpSocket(const haylen::net::SocketsClient::UdpSocketOptions& options, HaylenCallback events) override {
        haylen::net::UdpSocketClient result{};
        // clang-format off
        runMethod("openUdpSocket", [&](lua_State* L) {
            pushNetSocketsUdpSocketOptions(L, options);
            haylen::lua::ContractValues::pushCallback(L, events, &callNetUdpSocketEvent);
            callMethod(L, 2, 1);
            result = readNetUdpSocketObject(L, -1, objects);
            haylen::lua::ContractValues::handOver(L, -1, {}, "the caller of \"openUdpSocket\" of \"haylen.net.Sockets\", which the function returned it to");
        });
        // clang-format on
        return result;
    }

    [[nodiscard]] std::uint64_t getOpenSocketCount() noexcept override {
        std::uint64_t result{};
        try {
            // clang-format off
            runMethod("getOpenSocketCount", [&](lua_State* L) {
                callMethod(L, 0, 1);
                result = haylen::lua::Stack::read<std::uint64_t>(L, -1);
            });
            // clang-format on
        } catch (const std::exception& failure) {
            reportFailure(failure);
        }
        return result;
    }

  protected:
    void unbindObjects() noexcept override {
        objects.unbindProviders();
    }

  private:
    static void callNetSocketEvent(lua_State* L, int index, const haylen::core::ContractCallback& callback) {
        haylen::lua::ContractValues::Storage storage;
        const haylen::net::SocketClient::Event value = readNetSocketEvent(L, index, storage);
        const HaylenNetSocketEvent converted = haylen::net::SocketClient::Event::toC(value);
        callback.invoke(converted.header);
    }

    static void callNetUdpSocketEvent(lua_State* L, int index, const haylen::core::ContractCallback& callback) {
        haylen::lua::ContractValues::Storage storage;
        const haylen::net::UdpSocketClient::Event value = readNetUdpSocketEvent(L, index, storage);
        const HaylenNetUdpSocketEvent converted = haylen::net::UdpSocketClient::Event::toC(value);
        callback.invoke(converted.header);
    }

    static void callNetWebSocketEvent(lua_State* L, int index, const haylen::core::ContractCallback& callback) {
        haylen::lua::ContractValues::Storage storage;
        const haylen::net::WebSocketClient::Event value = readNetWebSocketEvent(L, index, storage);
        const HaylenNetWebSocketEvent converted = haylen::net::WebSocketClient::Event::toC(value);
        callback.invoke(converted.header);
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

    static void pushNetSocketsSocketOptions(lua_State* L, const haylen::net::SocketsClient::SocketOptions& value) {
        lua_createtable(L, 0, 3);
        haylen::lua::Stack::push(L, value.security);
        lua_setfield(L, -2, "security");
        haylen::lua::Stack::push(L, value.connectTimeout);
        lua_setfield(L, -2, "connectTimeout");
        haylen::lua::Stack::push(L, value.noDelay);
        lua_setfield(L, -2, "noDelay");
    }

    static void pushNetSocketsUdpSocketOptions(lua_State* L, const haylen::net::SocketsClient::UdpSocketOptions& value) {
        lua_createtable(L, 0, 4);
        haylen::lua::Stack::push(L, value.host);
        lua_setfield(L, -2, "host");
        haylen::lua::Stack::push(L, value.port);
        lua_setfield(L, -2, "port");
        haylen::lua::Stack::push(L, value.broadcast);
        lua_setfield(L, -2, "broadcast");
        haylen::lua::Stack::push(L, value.receiveBuffer);
        lua_setfield(L, -2, "receiveBuffer");
    }

    static void pushNetSocketsWebSocketOptions(lua_State* L, const haylen::net::SocketsClient::WebSocketOptions& value) {
        lua_createtable(L, 0, 4);
        pushStringList(L, value.protocols);
        lua_setfield(L, -2, "protocols");
        haylen::lua::Stack::push(L, value.maxMessageSize);
        lua_setfield(L, -2, "maxMessageSize");
        haylen::lua::Stack::push(L, value.connectTimeout);
        lua_setfield(L, -2, "connectTimeout");
        pushNetSocketsReconnect(L, value.reconnect);
        lua_setfield(L, -2, "reconnect");
    }

    static void pushStringList(lua_State* L, std::span<const HaylenString> items) {
        lua_createtable(L, static_cast<int>(items.size()), 0);
        for (std::size_t position = 0; position < items.size(); ++position) {
            haylen::lua::Stack::push(L, haylen::core::ContractValues::fromC(items[position]));
            lua_rawseti(L, -2, static_cast<lua_Integer>(position + 1));
        }
    }

    [[nodiscard]] static haylen::net::SocketClient::Event readNetSocketEvent(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::net::SocketClient::Event result;
        haylen::lua::ContractValues::readField(L, table, "kind", [&] { result.kind = haylen::lua::Stack::read<haylen::net::SocketClient::EventKind>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "data", [&] { result.data = haylen::lua::ContractValues::readBytes(L, -1, storage); });
        haylen::lua::ContractValues::readField(L, table, "code", [&] { result.code = haylen::lua::Stack::read<haylen::net::FailureCode>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "message", [&] { result.message = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, -1)); });
        return result;
    }

    [[nodiscard]] static haylen::net::SocketClient readNetSocketObject(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        HaylenObject object{};
        if (haylen::lua::ContractValues::testObject(L, index, "haylen.net.Socket", object)) {
            return haylen::net::SocketClient(object);
        }
        if (lua_istable(L, index)) {
            auto provider = std::make_unique<haylen::lua::net::ScriptedSocketProvider>();
            if (const std::string missing = provider->findMissing(L, index); !missing.empty()) {
                haylen::lua::ContractValues::refuseIncomplete(L, index, "haylen.net.Socket", missing);
            }
            provider->bindTable(haylen::lua::Reference(L, index));
            const HaylenObject made = provider->getProvidedObject();
            storage.keepUntilRelease(std::move(provider));
            return haylen::net::SocketClient(made);
        }
        haylen::lua::ContractValues::refuseObject(L, index, "haylen.net.Socket");
        return haylen::net::SocketClient();
    }

    [[nodiscard]] static haylen::net::UdpSocketClient::Event readNetUdpSocketEvent(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::net::UdpSocketClient::Event result;
        haylen::lua::ContractValues::readField(L, table, "kind", [&] { result.kind = haylen::lua::Stack::read<haylen::net::UdpSocketClient::EventKind>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "data", [&] { result.data = haylen::lua::ContractValues::readBytes(L, -1, storage); });
        haylen::lua::ContractValues::readField(L, table, "host", [&] { result.host = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, -1)); });
        haylen::lua::ContractValues::readField(L, table, "port", [&] { result.port = haylen::lua::Stack::read<std::uint32_t>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "code", [&] { result.code = haylen::lua::Stack::read<haylen::net::FailureCode>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "message", [&] { result.message = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, -1)); });
        return result;
    }

    [[nodiscard]] static haylen::net::UdpSocketClient readNetUdpSocketObject(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        HaylenObject object{};
        if (haylen::lua::ContractValues::testObject(L, index, "haylen.net.UdpSocket", object)) {
            return haylen::net::UdpSocketClient(object);
        }
        if (lua_istable(L, index)) {
            auto provider = std::make_unique<haylen::lua::net::ScriptedUdpSocketProvider>();
            if (const std::string missing = provider->findMissing(L, index); !missing.empty()) {
                haylen::lua::ContractValues::refuseIncomplete(L, index, "haylen.net.UdpSocket", missing);
            }
            provider->bindTable(haylen::lua::Reference(L, index));
            const HaylenObject made = provider->getProvidedObject();
            storage.keepUntilRelease(std::move(provider));
            return haylen::net::UdpSocketClient(made);
        }
        haylen::lua::ContractValues::refuseObject(L, index, "haylen.net.UdpSocket");
        return haylen::net::UdpSocketClient();
    }

    [[nodiscard]] static haylen::net::WebSocketClient::Event readNetWebSocketEvent(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::net::WebSocketClient::Event result;
        haylen::lua::ContractValues::readField(L, table, "kind", [&] { result.kind = haylen::lua::Stack::read<haylen::net::WebSocketClient::EventKind>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "data", [&] { result.data = haylen::lua::ContractValues::readBytes(L, -1, storage); });
        haylen::lua::ContractValues::readField(L, table, "messageKind", [&] { result.messageKind = haylen::lua::Stack::read<haylen::net::WebSocketClient::MessageKind>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "code", [&] { result.code = haylen::lua::Stack::read<haylen::net::FailureCode>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "message", [&] { result.message = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, -1)); });
        haylen::lua::ContractValues::readField(L, table, "closeCode", [&] { result.closeCode = haylen::lua::Stack::read<std::int32_t>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "protocol", [&] { result.protocol = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, -1)); });
        haylen::lua::ContractValues::readField(L, table, "attempt", [&] { result.attempt = haylen::lua::Stack::read<std::int32_t>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "delay", [&] { result.delay = haylen::lua::Stack::read<float>(L, -1); });
        return result;
    }

    [[nodiscard]] static haylen::net::WebSocketClient readNetWebSocketObject(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        HaylenObject object{};
        if (haylen::lua::ContractValues::testObject(L, index, "haylen.net.WebSocket", object)) {
            return haylen::net::WebSocketClient(object);
        }
        if (lua_istable(L, index)) {
            auto provider = std::make_unique<haylen::lua::net::ScriptedWebSocketProvider>();
            if (const std::string missing = provider->findMissing(L, index); !missing.empty()) {
                haylen::lua::ContractValues::refuseIncomplete(L, index, "haylen.net.WebSocket", missing);
            }
            provider->bindTable(haylen::lua::Reference(L, index));
            const HaylenObject made = provider->getProvidedObject();
            storage.keepUntilRelease(std::move(provider));
            return haylen::net::WebSocketClient(made);
        }
        haylen::lua::ContractValues::refuseObject(L, index, "haylen.net.WebSocket");
        return haylen::net::WebSocketClient();
    }

    haylen::lua::ContractValues::Storage objects;
};

} // namespace haylen::lua::net
