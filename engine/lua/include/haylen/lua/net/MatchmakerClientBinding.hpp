// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `de12574d1452e31af40970006dbc5c7f9d6d189d40be6109cf5a9a671a2291f8`.
#pragma once

#include <array>
#include <cstddef>
#include <lua.hpp>
#include <span>

#include "haylen/core/ContractStruct.hpp"
#include "haylen/core/Variant.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/VariantConverter.hpp"
#include "haylen/net/LobbyClient.hpp"
#include "haylen/net/MatchmakerClient.hpp"

namespace haylen::lua::net {

// The client of the interface `haylen.net.Matchmaker` for scripts, a userdata whose methods call the functions of the object that the C++ layer handed over. A service where players meet before a match, which a plugin adds to `Matchmakers` under a name, such as the lobbies of a store or of a cloud service. A player hosts a lobby, finds lobbies or joins one by its ID or its invite code, and the members of a lobby then reach each other through a transport.
class MatchmakerClientBinding final {
  public:
    static constexpr const char* kMetatable = "haylen.net.Matchmaker";

    // The methods of the client, which `lua::ContractClients::install` puts in its metatable.
    [[nodiscard]] static const luaL_Reg* getMethods() noexcept {
        static constexpr std::array<luaL_Reg, 5> methods{{
            {"hostLobby", &hostLobby},
            {"joinLobby", &joinLobby},
            {"joinOrHostLobby", &joinOrHostLobby},
            {"findLobbies", &findLobbies},
            {nullptr, nullptr},
        }};
        return methods.data();
    }

  private:
    static int hostLobby(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::net::MatchmakerClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto events = haylen::lua::ContractValues::readCallback(L, 2, &pushCNetLobbyEvent, storage);
            const auto options = readNetMatchmakerLobbyOptions(L, 3, storage);
            storage.handCallbacks();
            const auto result = client.hostLobby(events, options);
            haylen::lua::ContractValues::pushObject(L, result.getObject(), "haylen.net.Lobby");
            return 1;
        });
        // clang-format on
    }

    static int joinLobby(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::net::MatchmakerClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto lobby = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, 2));
            const auto events = haylen::lua::ContractValues::readCallback(L, 3, &pushCNetLobbyEvent, storage);
            const auto options = readNetMatchmakerJoinOptions(L, 4, storage);
            storage.handCallbacks();
            const auto result = client.joinLobby(lobby, events, options);
            haylen::lua::ContractValues::pushObject(L, result.getObject(), "haylen.net.Lobby");
            return 1;
        });
        // clang-format on
    }

    static int joinOrHostLobby(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::net::MatchmakerClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto filter = haylen::lua::VariantConverter::read(L, 2);
            const auto events = haylen::lua::ContractValues::readCallback(L, 3, &pushCNetLobbyEvent, storage);
            const auto options = readNetMatchmakerLobbyOptions(L, 4, storage);
            storage.handCallbacks();
            const auto result = client.joinOrHostLobby(filter, events, options);
            haylen::lua::ContractValues::pushObject(L, result.getObject(), "haylen.net.Lobby");
            return 1;
        });
        // clang-format on
    }

    static int findLobbies(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::net::MatchmakerClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto options = readNetMatchmakerSearchOptions(L, 2, storage);
            const auto done = haylen::lua::ContractValues::readCallback(L, 3, &pushCNetMatchmakerFound, storage);
            storage.handCallbacks();
            client.findLobbies(options, done);
            return 0;
        });
        // clang-format on
    }

    static void pushCNetLobbyEvent(lua_State* L, const void* value) {
        pushNetLobbyEvent(L, haylen::core::ContractStruct::read<haylen::net::LobbyClient::Event>(value));
    }

    static void pushCNetMatchmakerFound(lua_State* L, const void* value) {
        pushNetMatchmakerFound(L, haylen::core::ContractStruct::read<haylen::net::MatchmakerClient::Found>(value));
    }

    static void pushNetLobbyEvent(lua_State* L, const haylen::net::LobbyClient::Event& value) {
        lua_createtable(L, 0, 12);
        haylen::lua::Stack::push(L, value.kind);
        lua_setfield(L, -2, "kind");
        haylen::lua::Stack::push(L, value.lobby);
        lua_setfield(L, -2, "lobby");
        haylen::lua::Stack::push(L, value.inviteCode);
        lua_setfield(L, -2, "inviteCode");
        haylen::lua::Stack::push(L, value.member);
        lua_setfield(L, -2, "member");
        haylen::lua::Stack::push(L, value.name);
        lua_setfield(L, -2, "name");
        haylen::lua::Stack::push(L, value.maxMembers);
        lua_setfield(L, -2, "maxMembers");
        haylen::lua::VariantConverter::push(L, value.data);
        lua_setfield(L, -2, "data");
        haylen::lua::Stack::push(L, value.code);
        lua_setfield(L, -2, "code");
        haylen::lua::Stack::push(L, value.message);
        lua_setfield(L, -2, "message");
        haylen::lua::Stack::push(L, value.connected);
        lua_setfield(L, -2, "connected");
        haylen::lua::VariantConverter::push(L, value.memberData);
        lua_setfield(L, -2, "memberData");
        haylen::lua::Stack::push(L, value.locked);
        lua_setfield(L, -2, "locked");
    }

    static void pushNetMatchmakerFound(lua_State* L, const haylen::net::MatchmakerClient::Found& value) {
        lua_createtable(L, 0, 3);
        pushNetMatchmakerLobbyInfoList(L, value.lobbies);
        lua_setfield(L, -2, "lobbies");
        haylen::lua::Stack::push(L, value.code);
        lua_setfield(L, -2, "code");
        haylen::lua::Stack::push(L, value.message);
        lua_setfield(L, -2, "message");
    }

    static void pushNetMatchmakerLobbyInfo(lua_State* L, const haylen::net::MatchmakerClient::LobbyInfo& value) {
        lua_createtable(L, 0, 4);
        haylen::lua::Stack::push(L, value.id);
        lua_setfield(L, -2, "id");
        haylen::lua::Stack::push(L, value.memberCount);
        lua_setfield(L, -2, "memberCount");
        haylen::lua::Stack::push(L, value.maxMembers);
        lua_setfield(L, -2, "maxMembers");
        haylen::lua::VariantConverter::push(L, value.data);
        lua_setfield(L, -2, "data");
    }

    static void pushNetMatchmakerLobbyInfoList(lua_State* L, std::span<const HaylenNetMatchmakerLobbyInfo> items) {
        lua_createtable(L, static_cast<int>(items.size()), 0);
        for (std::size_t position = 0; position < items.size(); ++position) {
            pushNetMatchmakerLobbyInfo(L, haylen::net::MatchmakerClient::LobbyInfo::fromC(items[position]));
            lua_rawseti(L, -2, static_cast<lua_Integer>(position + 1));
        }
    }

    [[nodiscard]] static haylen::net::MatchmakerClient::JoinOptions readNetMatchmakerJoinOptions(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::net::MatchmakerClient::JoinOptions result;
        haylen::lua::ContractValues::readField(L, table, "memberData", [&] { result.memberData = haylen::lua::VariantConverter::read(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "appVersion", [&] { result.appVersion = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, -1)); });
        return result;
    }

    [[nodiscard]] static haylen::net::MatchmakerClient::LobbyOptions readNetMatchmakerLobbyOptions(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::net::MatchmakerClient::LobbyOptions result;
        haylen::lua::ContractValues::readField(L, table, "maxMembers", [&] { result.maxMembers = haylen::lua::Stack::read<std::uint32_t>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "visibility", [&] { result.visibility = haylen::lua::Stack::read<haylen::net::MatchmakerClient::Visibility>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "data", [&] { result.data = haylen::lua::VariantConverter::read(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "memberData", [&] { result.memberData = haylen::lua::VariantConverter::read(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "appVersion", [&] { result.appVersion = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, -1)); });
        return result;
    }

    [[nodiscard]] static haylen::net::MatchmakerClient::SearchOptions readNetMatchmakerSearchOptions(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::net::MatchmakerClient::SearchOptions result;
        haylen::lua::ContractValues::readField(L, table, "filter", [&] { result.filter = haylen::lua::VariantConverter::read(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "appVersion", [&] { result.appVersion = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, -1)); });
        return result;
    }
};

} // namespace haylen::lua::net
