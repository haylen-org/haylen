// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `feff0057923b9cf35eb9af5e6abd67f19b6e7c9ca2883366403d426798dc7895`.
#pragma once

#include <exception>
#include <lua.hpp>
#include <string_view>

#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/ScriptedProvider.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/platform/WebTransportConnectionClient.hpp"
#include "haylen/platform/WebTransportConnectionProvider.hpp"

namespace haylen::lua::platform {

// The provider of the interface `haylen.platform.WebTransportConnection` that a Lua table gives, calling the method of the table with the name of each function. One connection of `haylen.platform.WebTransports`, which writes on the frame thread. The one who opened it lets it go once with `release`, which closes the session without reporting anything more, so the server hears it close, and no call reaches it after that.
class ScriptedWebTransportConnectionProvider final : public haylen::platform::WebTransportConnectionProvider, public haylen::lua::ScriptedProvider {
  public:
    ScriptedWebTransportConnectionProvider() noexcept : ScriptedProvider(kName) {}

    static constexpr std::string_view kName = "haylen.platform.WebTransportConnection";

    [[nodiscard]] HaylenObject getProvidedObject() noexcept override {
        return getObject();
    }

    void write(haylen::platform::WebTransportConnectionClient::Stream stream, std::span<const std::byte> data) override {
        // clang-format off
        runMethod("write", [&](lua_State* L) {
            haylen::lua::Stack::push(L, stream);
            haylen::lua::ContractValues::pushBytes(L, data);
            callMethod(L, 2, 0);
        });
        // clang-format on
    }

    void release() noexcept override {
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
};

} // namespace haylen::lua::platform
