// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `f880169bfdddca35107d66df45b9a5c824eed1e8001d3151c414c8dfea48ff06`.
#pragma once

#include <cstddef>
#include <lua.hpp>
#include <memory>
#include <span>
#include <string>
#include <string_view>

#include "haylen/core/Variant.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/Reference.hpp"
#include "haylen/lua/ScriptedProvider.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/VariantConverter.hpp"
#include "haylen/lua/net/ScriptedLobbyProvider.hpp"
#include "haylen/net/FailureCode.hpp"
#include "haylen/net/LobbyClient.hpp"
#include "haylen/net/MatchmakerClient.hpp"
#include "haylen/net/MatchmakerProvider.hpp"

namespace haylen::lua::net {

// The provider of the interface `haylen.net.Matchmaker` that a Lua table gives, calling the method of the table with the name of each function. A service where players meet before a match, which a plugin adds to `Matchmakers` under a name, such as the lobbies of a store or of a cloud service. A player hosts a lobby, finds lobbies or joins one by its ID or its invite code, and the members of a lobby then reach each other through a transport.
class ScriptedMatchmakerProvider final : public haylen::net::MatchmakerProvider, public haylen::lua::ScriptedProvider {
  public:
    ScriptedMatchmakerProvider() noexcept : ScriptedProvider(kName) {}

    static constexpr std::string_view kName = "haylen.net.Matchmaker";

    [[nodiscard]] HaylenObject getProvidedObject() noexcept override {
        return getObject();
    }

    [[nodiscard]] std::string findMissing(lua_State* L, int index) const override {
        return nameMissing(L, index, {"hostLobby", "joinLobby", "findLobbies"});
    }

    [[nodiscard]] haylen::net::LobbyClient hostLobby(HaylenCallback events, const haylen::net::MatchmakerClient::LobbyOptions& options) override {
        haylen::net::LobbyClient result{};
        // clang-format off
        runMethod("hostLobby", [&](lua_State* L) {
            haylen::lua::ContractValues::pushCallback(L, events, &callNetLobbyEvent);
            pushNetMatchmakerLobbyOptions(L, options);
            callMethod(L, 2, 1);
            result = readNetLobbyObject(L, -1, objects);
            haylen::lua::ContractValues::handOver(L, -1, {}, "the caller of \"hostLobby\" of \"haylen.net.Matchmaker\", which the function returned it to");
        });
        // clang-format on
        return result;
    }

    [[nodiscard]] haylen::net::LobbyClient joinLobby(std::string_view lobby, HaylenCallback events) override {
        haylen::net::LobbyClient result{};
        // clang-format off
        runMethod("joinLobby", [&](lua_State* L) {
            haylen::lua::Stack::push(L, lobby);
            haylen::lua::ContractValues::pushCallback(L, events, &callNetLobbyEvent);
            callMethod(L, 2, 1);
            result = readNetLobbyObject(L, -1, objects);
            haylen::lua::ContractValues::handOver(L, -1, {}, "the caller of \"joinLobby\" of \"haylen.net.Matchmaker\", which the function returned it to");
        });
        // clang-format on
        return result;
    }

    void findLobbies(const haylen::core::Variant& filter, HaylenCallback done) override {
        // clang-format off
        runMethod("findLobbies", [&](lua_State* L) {
            haylen::lua::VariantConverter::push(L, filter);
            haylen::lua::ContractValues::pushCallback(L, done, &callNetMatchmakerFound);
            callCompleting(L, "findLobbies", 2, kNetMatchmakerFoundFailure);
        });
        // clang-format on
    }

  protected:
    void unbindObjects() noexcept override {
        objects.unbindProviders();
    }

  private:
    static constexpr FailedAnswer kNetMatchmakerFoundFailure{.holder = nullptr, .state = nullptr, .states = {}, .code = "code", .message = "message", .data = nullptr};

    static void callNetLobbyEvent(lua_State* L, int index, const haylen::core::ContractCallback& callback) {
        haylen::lua::ContractValues::Storage storage;
        const haylen::net::LobbyClient::Event value = readNetLobbyEvent(L, index, storage);
        const HaylenNetLobbyEvent converted = haylen::net::LobbyClient::Event::toC(value);
        callback.invoke(converted.header);
    }

    static void callNetMatchmakerFound(lua_State* L, int index, const haylen::core::ContractCallback& callback) {
        haylen::lua::ContractValues::Storage storage;
        const haylen::net::MatchmakerClient::Found value = readNetMatchmakerFound(L, index, storage);
        const HaylenNetMatchmakerFound converted = haylen::net::MatchmakerClient::Found::toC(value);
        callback.invoke(converted.header);
    }

    static void pushNetMatchmakerLobbyOptions(lua_State* L, const haylen::net::MatchmakerClient::LobbyOptions& value) {
        lua_createtable(L, 0, 3);
        haylen::lua::Stack::push(L, value.maxMembers);
        lua_setfield(L, -2, "maxMembers");
        haylen::lua::Stack::push(L, value.visibility);
        lua_setfield(L, -2, "visibility");
        haylen::lua::VariantConverter::push(L, value.data);
        lua_setfield(L, -2, "data");
    }

    [[nodiscard]] static haylen::net::LobbyClient::Event readNetLobbyEvent(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::net::LobbyClient::Event result;
        haylen::lua::ContractValues::readField(L, table, "kind", [&] { result.kind = haylen::lua::Stack::read<haylen::net::LobbyClient::EventKind>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "lobby", [&] { result.lobby = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, -1)); });
        haylen::lua::ContractValues::readField(L, table, "inviteCode", [&] { result.inviteCode = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, -1)); });
        haylen::lua::ContractValues::readField(L, table, "member", [&] { result.member = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, -1)); });
        haylen::lua::ContractValues::readField(L, table, "name", [&] { result.name = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, -1)); });
        haylen::lua::ContractValues::readField(L, table, "maxMembers", [&] { result.maxMembers = haylen::lua::Stack::read<std::uint32_t>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "data", [&] { result.data = haylen::lua::VariantConverter::read(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "code", [&] { result.code = haylen::lua::Stack::read<haylen::net::FailureCode>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "message", [&] { result.message = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, -1)); });
        haylen::lua::ContractValues::readField(L, table, "connected", [&] { result.connected = haylen::lua::Stack::read<bool>(L, -1); });
        return result;
    }

    [[nodiscard]] static haylen::net::LobbyClient readNetLobbyObject(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        HaylenObject object{};
        if (haylen::lua::ContractValues::testObject(L, index, "haylen.net.Lobby", object)) {
            return haylen::net::LobbyClient(object);
        }
        if (lua_istable(L, index)) {
            auto provider = std::make_unique<haylen::lua::net::ScriptedLobbyProvider>();
            if (const std::string missing = provider->findMissing(L, index); !missing.empty()) {
                haylen::lua::ContractValues::refuseIncomplete(L, index, "haylen.net.Lobby", missing);
            }
            provider->bindTable(haylen::lua::Reference(L, index));
            const HaylenObject made = provider->getProvidedObject();
            storage.keepUntilRelease(std::move(provider));
            return haylen::net::LobbyClient(made);
        }
        haylen::lua::ContractValues::refuseObject(L, index, "haylen.net.Lobby");
        return haylen::net::LobbyClient();
    }

    [[nodiscard]] static haylen::net::MatchmakerClient::Found readNetMatchmakerFound(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::net::MatchmakerClient::Found result;
        haylen::lua::ContractValues::readField(L, table, "lobbies", [&] { result.lobbies = readNetMatchmakerLobbyInfoList(L, -1, storage); });
        haylen::lua::ContractValues::readField(L, table, "code", [&] { result.code = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, -1)); });
        haylen::lua::ContractValues::readField(L, table, "message", [&] { result.message = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, -1)); });
        return result;
    }

    [[nodiscard]] static haylen::net::MatchmakerClient::LobbyInfo readNetMatchmakerLobbyInfo(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::net::MatchmakerClient::LobbyInfo result;
        haylen::lua::ContractValues::readField(L, table, "id", [&] { result.id = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, -1)); });
        haylen::lua::ContractValues::readField(L, table, "memberCount", [&] { result.memberCount = haylen::lua::Stack::read<std::uint32_t>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "maxMembers", [&] { result.maxMembers = haylen::lua::Stack::read<std::uint32_t>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "data", [&] { result.data = haylen::lua::VariantConverter::read(L, -1); });
        return result;
    }

    [[nodiscard]] static std::span<const HaylenNetMatchmakerLobbyInfo> readNetMatchmakerLobbyInfoList(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        const auto count = static_cast<std::size_t>(luaL_len(L, table));
        const std::span<HaylenNetMatchmakerLobbyInfo> items = storage.makeItems<HaylenNetMatchmakerLobbyInfo>(count);
        const std::span<haylen::net::MatchmakerClient::LobbyInfo> values = storage.makeItems<haylen::net::MatchmakerClient::LobbyInfo>(count);
        for (std::size_t position = 0; position < count; ++position) {
            haylen::lua::ContractValues::readItem(L, table, position + 1, [&] { values[position] = readNetMatchmakerLobbyInfo(L, -1, storage); });
            items[position] = haylen::net::MatchmakerClient::LobbyInfo::toC(values[position]);
        }
        return items;
    }

    haylen::lua::ContractValues::Storage objects;
};

} // namespace haylen::lua::net
