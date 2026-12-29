// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `dbcf8640319eec41fb7f5bd9d37eaebbeb48e269c6a8e49fbb10aa54b0a3b0ab`.
#pragma once

#include <exception>
#include <lua.hpp>
#include <string>
#include <string_view>

#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/ScriptedProvider.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/platform/WebTransportConnectionClient.hpp"
#include "haylen/platform/WebTransportConnectionProvider.hpp"

namespace haylen::lua::platform {

// The provider of the interface `haylen.platform.WebTransportConnection` that a Lua table gives, calling the method of the table with the name of each function. One connection of `haylen.platform.WebTransports`, one session with its streams and its datagrams, which writes on the frame thread. The one who opened it lets it go once with `release`, also from inside its events, which closes the session without reporting anything more, so the server hears it close, and no call reaches it after that.
class ScriptedWebTransportConnectionProvider final : public haylen::platform::WebTransportConnectionProvider, public haylen::lua::ScriptedProvider {
  public:
    ScriptedWebTransportConnectionProvider() noexcept : ScriptedProvider(kName) {}

    static constexpr std::string_view kName = "haylen.platform.WebTransportConnection";

    [[nodiscard]] HaylenObject getProvidedObject() noexcept override {
        return getObject();
    }

    [[nodiscard]] std::string findMissing(lua_State* L, int index) const override {
        return nameMissing(L, index, {"openStream", "write", "finishStream", "resetStream", "sendDatagram", "getBufferedAmount", "close"});
    }

    [[nodiscard]] std::int64_t openStream(const haylen::platform::WebTransportConnectionClient::StreamOptions& options) override {
        std::int64_t result{};
        // clang-format off
        runMethod("openStream", [&](lua_State* L) {
            pushPlatformWebTransportConnectionStreamOptions(L, options);
            callMethod(L, 1, 1);
            result = haylen::lua::Stack::read<std::int64_t>(L, -1);
        });
        // clang-format on
        return result;
    }

    void write(std::int64_t stream, std::span<const std::byte> data) override {
        // clang-format off
        runMethod("write", [&](lua_State* L) {
            haylen::lua::Stack::push(L, stream);
            haylen::lua::ContractValues::pushBytes(L, data);
            callMethod(L, 2, 0);
        });
        // clang-format on
    }

    void finishStream(std::int64_t stream) override {
        // clang-format off
        runMethod("finishStream", [&](lua_State* L) {
            haylen::lua::Stack::push(L, stream);
            callMethod(L, 1, 0);
        });
        // clang-format on
    }

    void resetStream(std::int64_t stream, std::uint32_t errorCode) override {
        // clang-format off
        runMethod("resetStream", [&](lua_State* L) {
            haylen::lua::Stack::push(L, stream);
            haylen::lua::Stack::push(L, errorCode);
            callMethod(L, 2, 0);
        });
        // clang-format on
    }

    void sendDatagram(std::span<const std::byte> data) override {
        // clang-format off
        runMethod("sendDatagram", [&](lua_State* L) {
            haylen::lua::ContractValues::pushBytes(L, data);
            callMethod(L, 1, 0);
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

    void close(std::uint32_t errorCode, std::string_view reason) noexcept override {
        try {
            // clang-format off
            runMethod("close", [&](lua_State* L) {
                haylen::lua::Stack::push(L, errorCode);
                haylen::lua::Stack::push(L, reason);
                callMethod(L, 2, 0);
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

  private:
    static void pushPlatformWebTransportConnectionStreamOptions(lua_State* L, const haylen::platform::WebTransportConnectionClient::StreamOptions& value) {
        lua_createtable(L, 0, 1);
        haylen::lua::Stack::push(L, value.bidirectional);
        lua_setfield(L, -2, "bidirectional");
    }
};

} // namespace haylen::lua::platform
