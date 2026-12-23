// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `e26612cd2151bb4a895b77024162ee8037b233d79de57ca8f0f78c9e4a146245`.
#pragma once

#include <exception>
#include <lua.hpp>
#include <string_view>

#include "haylen/core/Variant.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/ScriptedProvider.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/VariantConverter.hpp"
#include "haylen/net/LobbyProvider.hpp"

namespace haylen::lua::net {

// The provider of the interface `haylen.net.Lobby` that a Lua table gives, calling the method of the table with the name of each function. The place of one player in a lobby of a matchmaker, where players meet before a match, which reports what happens to the lobby through the callback that `hostLobby` or `joinLobby` of its matchmaker took, on the frame thread. Once it entered, a lobby reports `ownerChanged` with its owner and `joined` with every member, its own player among them, before anything else. The one who opened it lets it go once with `release`, which leaves the lobby without reporting anything more, and no call reaches it after that.
class ScriptedLobbyProvider final : public haylen::net::LobbyProvider, public haylen::lua::ScriptedProvider {
  public:
    ScriptedLobbyProvider() noexcept : ScriptedProvider(kName) {}

    static constexpr std::string_view kName = "haylen.net.Lobby";

    [[nodiscard]] HaylenObject getProvidedObject() noexcept override {
        return getObject();
    }

    void setData(const haylen::core::Variant& data) override {
        // clang-format off
        runMethod("setData", [&](lua_State* L) {
            haylen::lua::VariantConverter::push(L, data);
            callMethod(L, 1, 0);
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
        finish();
    }
};

} // namespace haylen::lua::net
