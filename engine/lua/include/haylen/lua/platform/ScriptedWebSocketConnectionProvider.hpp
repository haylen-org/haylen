// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `1ab3ef6ebc9ecb0c224f8a1da9d1bb7c896cfb48e25894c32fc9f4459e3da622`.
#pragma once

#include <exception>
#include <lua.hpp>
#include <string>
#include <string_view>

#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/ScriptedProvider.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/platform/WebSocketConnectionClient.hpp"
#include "haylen/platform/WebSocketConnectionProvider.hpp"

namespace haylen::lua::platform {

// The provider of the interface `haylen.platform.WebSocketConnection` that a Lua table gives, calling the method of the table with the name of each function. One connection of `haylen.platform.WebSockets`, which sends on the frame thread. The one who opened it lets it go once with `release`, which ends the connection without reporting anything more, and no call reaches it after that.
class ScriptedWebSocketConnectionProvider final : public haylen::platform::WebSocketConnectionProvider, public haylen::lua::ScriptedProvider {
  public:
    ScriptedWebSocketConnectionProvider() noexcept : ScriptedProvider(kName) {}

    static constexpr std::string_view kName = "haylen.platform.WebSocketConnection";

    [[nodiscard]] HaylenObject getProvidedObject() noexcept override {
        return getObject();
    }

    [[nodiscard]] std::string findMissing(lua_State* L, int index) const override {
        return nameMissing(L, index, {"send", "close", "getBufferedAmount"});
    }

    void send(std::span<const std::byte> data, haylen::platform::WebSocketConnectionClient::MessageKind kind) override {
        // clang-format off
        runMethod("send", [&](lua_State* L) {
            haylen::lua::ContractValues::pushBytes(L, data);
            haylen::lua::Stack::push(L, kind);
            callMethod(L, 2, 0);
        });
        // clang-format on
    }

    void close(std::int32_t code, std::string_view reason) noexcept override {
        try {
            // clang-format off
            runMethod("close", [&](lua_State* L) {
                haylen::lua::Stack::push(L, code);
                haylen::lua::Stack::push(L, reason);
                callMethod(L, 2, 0);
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
