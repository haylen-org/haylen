// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `899bdd56a878b79ef9e5ca1352c0fe40682b89635432bb7288b1ceff953126e6`.
#pragma once

#include <exception>
#include <lua.hpp>
#include <string>
#include <string_view>

#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/ScriptedProvider.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/net/LobbyConnectionClient.hpp"
#include "haylen/net/LobbyConnectionProvider.hpp"

namespace haylen::lua::net {

// The provider of the interface `haylen.net.LobbyConnection` that a Lua table gives, calling the method of the table with the name of each function. The connection of the player to a lobby server, which `Lobbies` opened. While it lasts, its name in `Matchmakers` hosts, joins and finds the lobbies of the server, and the same name in `Transports` opens the peers of a lobby. The one who opened it lets it go once with `release`, which leaves every lobby and ends the connection to the server.
class ScriptedLobbyConnectionProvider final : public haylen::net::LobbyConnectionProvider, public haylen::lua::ScriptedProvider {
  public:
    ScriptedLobbyConnectionProvider() noexcept : ScriptedProvider(kName) {}

    static constexpr std::string_view kName = "haylen.net.LobbyConnection";

    [[nodiscard]] HaylenObject getProvidedObject() noexcept override {
        return getObject();
    }

    [[nodiscard]] std::string findMissing(lua_State* L, int index) const override {
        return nameMissing(L, index, {"getState", "getMessage"});
    }

    [[nodiscard]] haylen::net::LobbyConnectionClient::State getState() noexcept override {
        haylen::net::LobbyConnectionClient::State result{};
        try {
            // clang-format off
            runMethod("getState", [&](lua_State* L) {
                callMethod(L, 0, 1);
                result = haylen::lua::Stack::read<haylen::net::LobbyConnectionClient::State>(L, -1);
            });
            // clang-format on
        } catch (const std::exception& failure) {
            reportFailure(failure);
        }
        return result;
    }

    [[nodiscard]] std::string_view getMessage() noexcept override {
        results.clear();
        std::string_view result{};
        try {
            // clang-format off
            runMethod("getMessage", [&](lua_State* L) {
                callMethod(L, 0, 1);
                result = results.keepText(haylen::lua::Stack::read<std::string_view>(L, -1));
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

  private:
    haylen::lua::ContractValues::Storage results;
};

} // namespace haylen::lua::net
