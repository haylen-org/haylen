// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `6c975ead57c014f08d4830d95d604b14c7146edafc23405270a0ccc508890970`.
#pragma once

#include <exception>
#include <lua.hpp>
#include <string>
#include <string_view>

#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/ScriptedProvider.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/platform/SocketConnectionProvider.hpp"

namespace haylen::lua::platform {

// The provider of the interface `haylen.platform.SocketConnection` that a Lua table gives, calling the method of the table with the name of each function. One TCP connection of `haylen.platform.Sockets`, which sends on the frame thread. The one who opened it lets it go once with `release`, which ends the connection without reporting anything more, and no call reaches it after that.
class ScriptedSocketConnectionProvider final : public haylen::platform::SocketConnectionProvider, public haylen::lua::ScriptedProvider {
  public:
    ScriptedSocketConnectionProvider() noexcept : ScriptedProvider(kName) {}

    static constexpr std::string_view kName = "haylen.platform.SocketConnection";

    [[nodiscard]] HaylenObject getProvidedObject() noexcept override {
        return getObject();
    }

    [[nodiscard]] std::string findMissing(lua_State* L, int index) const override {
        return nameMissing(L, index, {"send", "shutdownSend", "close", "getBufferedAmount"});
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

} // namespace haylen::lua::platform
