#include "net/LobbyBinding.hpp"

#include <array>
#include <optional>
#include <span>
#include <utility>

#include "haylen/core/Engine.hpp"
#include "haylen/core/Failure.hpp"
#include "haylen/core/LifetimeSource.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ClassBuilder.hpp"
#include "haylen/lua/Options.hpp"
#include "haylen/lua/Runtime.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/Userdata.hpp"
#include "haylen/lua/VariantConverter.hpp"
#include "haylen/net/Failure.hpp"
#include "haylen/net/NetPlugin.hpp"
#include "net/Failures.hpp"
#include "runtime/Owners.hpp"

namespace haylen::lua::net {

// Hosts a lobby with `hostLobby(matchmaker, {maxMembers = count, visibility = name, data = map, owner = owner})`, whose place answers at once and enters once the matchmaker made the lobby.
int LobbyBinding::hostLobby(lua_State* L) {
    const std::string matchmaker = lua::Stack::read<std::string>(L, 1);
    haylen::net::Lobby::Options options;
    const std::optional<lua::Options> fields = lua::Options::find(L, 2, {kHostOptions});
    if (fields) {
        fields->read("maxMembers", options.maxMembers);
        fields->read("visibility", options.visibility);
        if (fields->push("data")) {
            options.data = lua::VariantConverter::read(L, -1, haylen::core::Variant::Kind::Map);
            lua_pop(L, 1);
        }
    }

    const lua::Owners::Listener owner = lua::Owners::readOwner(L, fields);
    lua::Userdata::emplace<haylen::net::Lobby>(L, lua::Runtime::getEngine(L).getService<haylen::net::NetPlugin>().hostLobby(matchmaker, options, owner.lifetime));
    lua::Owners::hold(L, owner.owner);
    return 1;
}

// Joins a lobby with `joinLobby(matchmaker, lobby, {owner = owner})` by its ID or its invite code.
int LobbyBinding::joinLobby(lua_State* L) {
    const std::string matchmaker = lua::Stack::read<std::string>(L, 1);
    const std::string lobby = lua::Stack::read<std::string>(L, 2);
    const lua::Owners::Listener owner = lua::Owners::readOwner(L, 3);
    lua::Userdata::emplace<haylen::net::Lobby>(L, lua::Runtime::getEngine(L).getService<haylen::net::NetPlugin>().joinLobby(matchmaker, lobby, owner.lifetime));
    lua::Owners::hold(L, owner.owner);
    return 1;
}

// Searches lobbies with `findLobbiesAsync(matchmaker, {filter = map, owner = owner, cancel = cancellation})`, whose promise resolves with the list of the lobbies found.
int LobbyBinding::findLobbiesAsync(lua_State* L) {
    const std::string matchmaker = lua::Stack::read<std::string>(L, 1);
    haylen::core::Variant filter;
    if (const std::optional<lua::Options> fields = lua::Options::find(L, 2, {kFindOptions, lua::Promise::kTieOptions})) {
        if (fields->push("filter")) {
            filter = lua::VariantConverter::read(L, -1, haylen::core::Variant::Kind::Map);
            lua_pop(L, 1);
        }
    }

    haylen::core::Engine& engine = lua::Runtime::getEngine(L);
    const lua::Promise promise(engine);
    const auto search = std::make_shared<haylen::core::LifetimeSource>();
    promise.tie(L, 2, "net.findLobbiesAsync", [search] { search->end(); });
    engine.getService<haylen::net::NetPlugin>().findLobbies(matchmaker, filter, search->getLifetime(), [promise](const haylen::net::MatchmakerClient::Found& found) { settle(promise, found); });
    promise.push(L);
    return 1;
}

// The answer lives only while the callback of the matchmaker runs, so its lobbies are copied before the coroutine resumes.
void LobbyBinding::settle(const lua::Promise& promise, const haylen::net::MatchmakerClient::Found& found) {
    if (!found.code.empty() || !found.message.empty()) {
        promise.reject(haylen::core::Failure{.code = std::string(found.code.empty() ? haylen::core::Failure::kFailed : found.code), .message = std::string(found.message)});
        return;
    }

    auto lobbies = std::make_shared<std::vector<Found>>();
    lobbies->reserve(found.lobbies.size());
    for (const HaylenNetMatchmakerLobbyInfo& item : found.lobbies) {
        const haylen::net::MatchmakerClient::LobbyInfo info = haylen::net::MatchmakerClient::LobbyInfo::fromC(item);
        lobbies->push_back({.id = std::string(info.id), .memberCount = info.memberCount, .maxMembers = info.maxMembers, .data = info.data});
    }

    promise.resolveWith([lobbies](lua_State* L) { pushFound(L, *lobbies); });
}

void LobbyBinding::pushFound(lua_State* L, const std::vector<Found>& lobbies) {
    lua_createtable(L, static_cast<int>(lobbies.size()), 0);
    for (std::size_t index = 0; index < lobbies.size(); ++index) {
        const Found& lobby = lobbies[index];
        lua_createtable(L, 0, 4);
        lua::Stack::push(L, std::string_view(lobby.id));
        lua_setfield(L, -2, "id");
        lua::Stack::push(L, lobby.memberCount);
        lua_setfield(L, -2, "memberCount");
        lua::Stack::push(L, lobby.maxMembers);
        lua_setfield(L, -2, "maxMembers");
        lua::VariantConverter::push(L, lobby.data);
        lua_setfield(L, -2, "data");
        lua_rawseti(L, -2, static_cast<lua_Integer>(index + 1));
    }
}

// Answers the list of the events that arrived since the last call, which the lobby hands over before any of them becomes a table.
int LobbyBinding::receive(lua_State* L) {
    haylen::net::Lobby& lobby = lua::Userdata::check<haylen::net::Lobby>(L, 1);
    std::vector<haylen::net::Lobby::Event> events;
    lobby.receive([&events](const haylen::net::Lobby::Event& event) { events.push_back(event); });
    lua_createtable(L, static_cast<int>(events.size()), 0);
    for (std::size_t index = 0; index < events.size(); ++index) {
        const haylen::net::Lobby::Event& event = events[index];
        lua_createtable(L, 0, 5);
        lua::Stack::push(L, event.kind);
        lua_setfield(L, -2, "kind");
        lua::Stack::push(L, std::string_view(event.member));
        lua_setfield(L, -2, "member");
        lua::Stack::push(L, std::string_view(event.name));
        lua_setfield(L, -2, "name");
        if (event.kind == haylen::net::Lobby::EventKind::Failed || event.kind == haylen::net::Lobby::EventKind::Closed) {
            lua::Stack::push(L, event.code);
            lua_setfield(L, -2, "code");
            lua::Stack::push(L, std::string_view(event.message));
            lua_setfield(L, -2, "message");
        }

        if (event.kind == haylen::net::Lobby::EventKind::ConnectionChanged) {
            lua::Stack::push(L, event.connected);
            lua_setfield(L, -2, "connected");
        }

        lua_rawseti(L, -2, static_cast<lua_Integer>(index + 1));
    }

    return 1;
}

int LobbyBinding::replaceData(lua_State* L) {
    const haylen::net::Lobby& lobby = lua::Userdata::check<haylen::net::Lobby>(L, 1);
    lobby.replaceData(lua::VariantConverter::read(L, 2, haylen::core::Variant::Kind::Map));
    return 0;
}

int LobbyBinding::close(lua_State* L) {
    lua::Userdata::check<haylen::net::Lobby>(L, 1).close();
    return 0;
}

int LobbyBinding::getState(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<haylen::net::Lobby>(L, 1).getState());
    return 1;
}

int LobbyBinding::getId(lua_State* L) {
    lua::Stack::push(L, std::string_view(lua::Userdata::check<haylen::net::Lobby>(L, 1).getId()));
    return 1;
}

int LobbyBinding::getInviteCode(lua_State* L) {
    lua::Stack::push(L, std::string_view(lua::Userdata::check<haylen::net::Lobby>(L, 1).getInviteCode()));
    return 1;
}

int LobbyBinding::getOwner(lua_State* L) {
    lua::Stack::push(L, std::string_view(lua::Userdata::check<haylen::net::Lobby>(L, 1).getOwner()));
    return 1;
}

int LobbyBinding::getLocalMember(lua_State* L) {
    lua::Stack::push(L, std::string_view(lua::Userdata::check<haylen::net::Lobby>(L, 1).getLocalMember()));
    return 1;
}

int LobbyBinding::getMaxMembers(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<haylen::net::Lobby>(L, 1).getMaxMembers());
    return 1;
}

int LobbyBinding::getData(lua_State* L) {
    lua::VariantConverter::push(L, lua::Userdata::check<haylen::net::Lobby>(L, 1).getData());
    return 1;
}

int LobbyBinding::getMembers(lua_State* L) {
    const std::span<const haylen::net::Lobby::Member> members = lua::Userdata::check<haylen::net::Lobby>(L, 1).getMembers();
    lua_createtable(L, static_cast<int>(members.size()), 0);
    for (std::size_t index = 0; index < members.size(); ++index) {
        lua_createtable(L, 0, 3);
        lua::Stack::push(L, std::string_view(members[index].id));
        lua_setfield(L, -2, "id");
        lua::Stack::push(L, std::string_view(members[index].name));
        lua_setfield(L, -2, "name");
        lua::Stack::push(L, members[index].connected);
        lua_setfield(L, -2, "connected");
        lua_rawseti(L, -2, static_cast<lua_Integer>(index + 1));
    }

    return 1;
}

int LobbyBinding::getFailure(lua_State* L) {
    Failures::push(L, lua::Userdata::check<haylen::net::Lobby>(L, 1).getFailure());
    return 1;
}

void LobbyBinding::addFunctions(lua_State* L) {
    const auto functions = std::to_array<luaL_Reg>({
        {"hostLobby", &lua::Binding::native<&Failures::coded<&hostLobby>>},
        {"joinLobby", &lua::Binding::native<&Failures::coded<&joinLobby>>},
        {"findLobbiesAsync", &lua::Binding::native<&Failures::coded<&findLobbiesAsync>>},
        {nullptr, nullptr},
    });
    luaL_setfuncs(L, functions.data(), 0);
}

void LobbyBinding::install(lua_State* L) {
    lua::ClassBuilder<haylen::net::Lobby>(L).function("receive", &lua::Binding::native<&Failures::coded<&receive>>).function("replaceData", &lua::Binding::native<&Failures::coded<&replaceData>>).function("close", &lua::Binding::native<&Failures::coded<&close>>).property("state", &lua::Binding::native<&Failures::coded<&getState>>).property("id", &lua::Binding::native<&Failures::coded<&getId>>).property("inviteCode", &lua::Binding::native<&Failures::coded<&getInviteCode>>).property("owner", &lua::Binding::native<&Failures::coded<&getOwner>>).property("localMember", &lua::Binding::native<&Failures::coded<&getLocalMember>>).property("maxMembers", &lua::Binding::native<&Failures::coded<&getMaxMembers>>).property("data", &lua::Binding::native<&Failures::coded<&getData>>).property("members", &lua::Binding::native<&Failures::coded<&getMembers>>).property("failure", &lua::Binding::native<&Failures::coded<&getFailure>>).install();
}

} // namespace haylen::lua::net
