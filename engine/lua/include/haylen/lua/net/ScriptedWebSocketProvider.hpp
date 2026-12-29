// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `6e2a7ac26b3a52254b29d944d3ec09f55ca113965121bb61918e2e42ce84a972`.
#pragma once

#include <exception>
#include <lua.hpp>
#include <string>
#include <string_view>

#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/ScriptedProvider.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/net/WebSocketClient.hpp"
#include "haylen/net/WebSocketProvider.hpp"

namespace haylen::lua::net {

// The provider of the interface `haylen.net.WebSocket` that a Lua table gives, calling the method of the table with the name of each function. One WebSocket that `Sockets` opened: it sends and receives whole messages, answers the pings of the server and connects again by itself when its options ask for it. The one who opened it lets it go once with `release`, which ends the connection without reporting anything more, and no call reaches it after that.
class ScriptedWebSocketProvider final : public haylen::net::WebSocketProvider, public haylen::lua::ScriptedProvider {
  public:
    ScriptedWebSocketProvider() noexcept : ScriptedProvider(kName) {}

    static constexpr std::string_view kName = "haylen.net.WebSocket";

    [[nodiscard]] HaylenObject getProvidedObject() noexcept override {
        return getObject();
    }

    [[nodiscard]] std::string findMissing(lua_State* L, int index) const override {
        return nameMissing(L, index, {"getState", "send", "ping", "getRoundTrip", "getBufferedAmount", "close"});
    }

    [[nodiscard]] haylen::net::WebSocketClient::State getState() noexcept override {
        haylen::net::WebSocketClient::State result{};
        try {
            // clang-format off
            runMethod("getState", [&](lua_State* L) {
                callMethod(L, 0, 1);
                result = haylen::lua::Stack::read<haylen::net::WebSocketClient::State>(L, -1);
            });
            // clang-format on
        } catch (const std::exception& failure) {
            reportFailure(failure);
        }
        return result;
    }

    void send(std::span<const std::byte> data, haylen::net::WebSocketClient::MessageKind kind) override {
        // clang-format off
        runMethod("send", [&](lua_State* L) {
            haylen::lua::ContractValues::pushBytes(L, data);
            haylen::lua::Stack::push(L, kind);
            callMethod(L, 2, 0);
        });
        // clang-format on
    }

    void ping(std::span<const std::byte> payload) override {
        // clang-format off
        runMethod("ping", [&](lua_State* L) {
            haylen::lua::ContractValues::pushBytes(L, payload);
            callMethod(L, 1, 0);
        });
        // clang-format on
    }

    [[nodiscard]] double getRoundTrip() noexcept override {
        double result{};
        try {
            // clang-format off
            runMethod("getRoundTrip", [&](lua_State* L) {
                callMethod(L, 0, 1);
                result = haylen::lua::Stack::read<double>(L, -1);
            });
            // clang-format on
        } catch (const std::exception& failure) {
            reportFailure(failure);
        }
        return result;
    }

    [[nodiscard]] std::uint64_t getBufferedAmount() noexcept override {
        std::uint64_t result{};
        try {
            // clang-format off
            runMethod("getBufferedAmount", [&](lua_State* L) {
                callMethod(L, 0, 1);
                result = haylen::lua::Stack::read<std::uint64_t>(L, -1);
            });
            // clang-format on
        } catch (const std::exception& failure) {
            reportFailure(failure);
        }
        return result;
    }

    void close(std::int32_t closeCode, std::string_view reason) override {
        // clang-format off
        runMethod("close", [&](lua_State* L) {
            haylen::lua::Stack::push(L, closeCode);
            haylen::lua::Stack::push(L, reason);
            callMethod(L, 2, 0);
        });
        // clang-format on
    }

    void release() noexcept override {
        if (isBound()) {
            try {
                // clang-format off
                static_cast<void>(tryMethod("release", [&](lua_State* L) {
                    callMethod(L, 0, 0);
                }));
                // clang-format on
            } catch (const std::exception& failure) {
                reportFailure(failure);
            }
        }
        finish();
    }
};

} // namespace haylen::lua::net
