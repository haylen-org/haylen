// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `d686e133be9fa790c6a7bc2684aa80ccae4b093bbb31dbaca47618ec9707a8fe`.
#pragma once

#include <exception>
#include <string_view>

#include "haylen/lua/ScriptedProvider.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/net/SocketsProvider.hpp"

namespace haylen::lua::net {

// The provider of `haylen.net.Sockets` that the Lua part of a plugin gives through the table that its plugin file provides under the name of the service, calling the method of the table with the name of each function. The sockets of one engine, which the plugin keeps alive until they close and closes when the app stops.
class ScriptedSockets final : public haylen::net::SocketsProvider, public haylen::lua::ScriptedProvider {
  public:
    ScriptedSockets() noexcept : ScriptedProvider(kService) {}

    static constexpr std::string_view kService = "haylen.net.Sockets";

    [[nodiscard]] HaylenObject getProvidedObject() noexcept override {
        return getObject();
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
};

} // namespace haylen::lua::net
