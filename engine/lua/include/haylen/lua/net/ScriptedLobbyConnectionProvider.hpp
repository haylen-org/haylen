// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `3c73967eb994ccfa7c05fc827107462fdc5dfcb18a8dcd4db9baae84052afe56`.
#pragma once

#include <exception>
#include <lua.hpp>
#include <string>
#include <string_view>

#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/ScriptedProvider.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/net/FailureCode.hpp"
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
        return nameMissing(L, index, {"getState", "getFailure"});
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

    [[nodiscard]] haylen::net::LobbyConnectionClient::Failure getFailure() noexcept override {
        results.clear();
        haylen::net::LobbyConnectionClient::Failure result{};
        try {
            // clang-format off
            runMethod("getFailure", [&](lua_State* L) {
                callMethod(L, 0, 1);
                result = readNetLobbyConnectionFailure(L, -1, results);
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
    [[nodiscard]] static haylen::net::LobbyConnectionClient::Failure readNetLobbyConnectionFailure(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::net::LobbyConnectionClient::Failure result;
        haylen::lua::ContractValues::readField(L, table, "code", [&] { result.code = haylen::lua::Stack::read<haylen::net::FailureCode>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "message", [&] { result.message = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, -1)); });
        return result;
    }

    haylen::lua::ContractValues::Storage results;
};

} // namespace haylen::lua::net
