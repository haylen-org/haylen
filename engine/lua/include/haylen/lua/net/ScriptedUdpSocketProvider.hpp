// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `aa3464961d549de1f4a352a1825b86bbc06ef738d6c63b3e9e657d70c8d5f2a8`.
#pragma once

#include <exception>
#include <lua.hpp>
#include <string>
#include <string_view>

#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/ScriptedProvider.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/net/UdpSocketClient.hpp"
#include "haylen/net/UdpSocketProvider.hpp"

namespace haylen::lua::net {

// The provider of the interface `haylen.net.UdpSocket` that a Lua table gives, calling the method of the table with the name of each function. One UDP socket that `Sockets` opened, which sends datagrams to any host and receives those that reach its port. The one who opened it lets it go once with `release`, which ends the socket without reporting anything more, once the datagrams sent before left, and no call reaches it after that.
class ScriptedUdpSocketProvider final : public haylen::net::UdpSocketProvider, public haylen::lua::ScriptedProvider {
  public:
    ScriptedUdpSocketProvider() noexcept : ScriptedProvider(kName) {}

    static constexpr std::string_view kName = "haylen.net.UdpSocket";

    [[nodiscard]] HaylenObject getProvidedObject() noexcept override {
        return getObject();
    }

    [[nodiscard]] std::string findMissing(lua_State* L, int index) const override {
        return nameMissing(L, index, {"getState", "getPort", "send", "getBufferedAmount", "close"});
    }

    [[nodiscard]] haylen::net::UdpSocketClient::State getState() noexcept override {
        haylen::net::UdpSocketClient::State result{};
        try {
            // clang-format off
            runMethod("getState", [&](lua_State* L) {
                callMethod(L, 0, 1);
                result = haylen::lua::Stack::read<haylen::net::UdpSocketClient::State>(L, -1);
            });
            // clang-format on
        } catch (const std::exception& failure) {
            reportFailure(failure);
        }
        return result;
    }

    [[nodiscard]] std::uint32_t getPort() noexcept override {
        std::uint32_t result{};
        try {
            // clang-format off
            runMethod("getPort", [&](lua_State* L) {
                callMethod(L, 0, 1);
                result = haylen::lua::Stack::read<std::uint32_t>(L, -1);
            });
            // clang-format on
        } catch (const std::exception& failure) {
            reportFailure(failure);
        }
        return result;
    }

    void send(std::string_view host, std::uint32_t port, std::span<const std::byte> data) override {
        // clang-format off
        runMethod("send", [&](lua_State* L) {
            haylen::lua::Stack::push(L, host);
            haylen::lua::Stack::push(L, port);
            haylen::lua::ContractValues::pushBytes(L, data);
            callMethod(L, 3, 0);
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
