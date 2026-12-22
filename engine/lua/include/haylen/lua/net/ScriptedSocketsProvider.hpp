// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `eca895248ab3047f19dcca1f8b973cfac57da1f4f6cf0586cb5923962b67a688`.
#pragma once

#include <exception>
#include <lua.hpp>
#include <string_view>

#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/ScriptedProvider.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/net/SocketsProvider.hpp"

namespace haylen::lua::net {

// The provider of the service `haylen.net.Sockets` that a Lua table gives, calling the method of the table with the name of each function. The sockets of one engine, which the plugin keeps alive until they close and closes when the app stops.
class ScriptedSocketsProvider final : public haylen::net::SocketsProvider, public haylen::lua::ScriptedProvider {
  public:
    ScriptedSocketsProvider() noexcept : ScriptedProvider(kName) {}

    static constexpr std::string_view kName = "haylen.net.Sockets";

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
