// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `6089ebe689496e73d91d301ffc3335410844bc9d8f6baa5b0b02c6b9b3b9d0e3`.
#pragma once

#include <exception>
#include <string_view>

#include "haylen/lua/ScriptedService.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/net/SocketsProvider.hpp"

namespace haylen::lua::net {

// The provider of `haylen.net.Sockets` that the Lua part of a plugin gives through the table that its plugin file provides under the name of the service, calling the method of the table with the name of each function. The sockets of one engine, which the plugin keeps alive until they close and closes when the app stops.
class ScriptedSockets final : public haylen::net::SocketsProvider, public haylen::lua::ScriptedService {
  public:
    ScriptedSockets() noexcept : ScriptedService(kService) {}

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
