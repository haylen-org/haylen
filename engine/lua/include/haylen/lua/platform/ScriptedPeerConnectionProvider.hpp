// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `51ad3c472b24993558cd1221419fe2c113e2e1c2b35604fb2b1bc1c379280274`.
#pragma once

#include <exception>
#include <lua.hpp>
#include <string_view>

#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/ScriptedProvider.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/platform/PeerConnectionClient.hpp"
#include "haylen/platform/PeerConnectionProvider.hpp"

namespace haylen::lua::platform {

// The provider of the interface `haylen.platform.PeerConnection` that a Lua table gives, calling the method of the table with the name of each function. One connection of `haylen.platform.PeerConnections`, which signals and sends on the frame thread. The one who opened it lets it go once with `release`, which ends the connection without reporting anything more, so the other side hears it close, and no call reaches it after that.
class ScriptedPeerConnectionProvider final : public haylen::platform::PeerConnectionProvider, public haylen::lua::ScriptedProvider {
  public:
    ScriptedPeerConnectionProvider() noexcept : ScriptedProvider(kName) {}

    static constexpr std::string_view kName = "haylen.platform.PeerConnection";

    [[nodiscard]] HaylenObject getProvidedObject() noexcept override {
        return getObject();
    }

    void offer() override {
        // clang-format off
        runMethod("offer", [&](lua_State* L) {
            callMethod(L, 0, 0);
        });
        // clang-format on
    }

    void signal(std::string_view text) override {
        // clang-format off
        runMethod("signal", [&](lua_State* L) {
            haylen::lua::Stack::push(L, text);
            callMethod(L, 1, 0);
        });
        // clang-format on
    }

    void send(haylen::platform::PeerConnectionClient::Channel channel, std::span<const std::byte> data) override {
        // clang-format off
        runMethod("send", [&](lua_State* L) {
            haylen::lua::Stack::push(L, channel);
            haylen::lua::ContractValues::pushBytes(L, data);
            callMethod(L, 2, 0);
        });
        // clang-format on
    }

    void release() noexcept override {
        if (isBound()) {
            try {
                // clang-format off
                runMethod("release", [&](lua_State* L) {
                    callMethod(L, 0, 0);
                });
                // clang-format on
            } catch (const std::exception& failure) {
                reportFailure(failure);
            }
        }
        finish();
    }
};

} // namespace haylen::lua::platform
