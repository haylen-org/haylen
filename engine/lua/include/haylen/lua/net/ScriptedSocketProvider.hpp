// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `f099b3ba375c584aeba0b16472f0247286c98cfb02f879d13e09e04ca5160fde`.
#pragma once

#include <exception>
#include <lua.hpp>
#include <string>
#include <string_view>

#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/ScriptedProvider.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/net/SocketClient.hpp"
#include "haylen/net/SocketProvider.hpp"

namespace haylen::lua::net {

// The provider of the interface `haylen.net.Socket` that a Lua table gives, calling the method of the table with the name of each function. One TCP connection that `Sockets` opened, with TLS when its options ask for it, which carries bytes in order both ways. The one who opened it lets it go once with `release`, which ends the connection without reporting anything more, and no call reaches it after that.
class ScriptedSocketProvider final : public haylen::net::SocketProvider, public haylen::lua::ScriptedProvider {
  public:
    ScriptedSocketProvider() noexcept : ScriptedProvider(kName) {}

    static constexpr std::string_view kName = "haylen.net.Socket";

    [[nodiscard]] HaylenObject getProvidedObject() noexcept override {
        return getObject();
    }

    [[nodiscard]] std::string findMissing(lua_State* L, int index) const override {
        return nameMissing(L, index, {"getState", "send", "shutdownSend", "getBufferedAmount", "close"});
    }

    [[nodiscard]] haylen::net::SocketClient::State getState() noexcept override {
        haylen::net::SocketClient::State result{};
        try {
            // clang-format off
            runMethod("getState", [&](lua_State* L) {
                callMethod(L, 0, 1);
                result = haylen::lua::Stack::read<haylen::net::SocketClient::State>(L, -1);
            });
            // clang-format on
        } catch (const std::exception& failure) {
            reportFailure(failure);
        }
        return result;
    }

    void send(std::span<const std::byte> data) override {
        // clang-format off
        runMethod("send", [&](lua_State* L) {
            haylen::lua::ContractValues::pushBytes(L, data);
            callMethod(L, 1, 0);
        });
        // clang-format on
    }

    void shutdownSend() override {
        // clang-format off
        runMethod("shutdownSend", [&](lua_State* L) {
            callMethod(L, 0, 0);
        });
        // clang-format on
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

    void close() noexcept override {
        try {
            // clang-format off
            runMethod("close", [&](lua_State* L) {
                callMethod(L, 0, 0);
            });
            // clang-format on
        } catch (const std::exception& failure) {
            reportFailure(failure);
        }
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
