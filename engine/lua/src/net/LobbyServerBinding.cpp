#include "net/LobbyServerBinding.hpp"

#include <memory>
#include <optional>
#include <utility>

#include "haylen/core/Engine.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ClassBuilder.hpp"
#include "haylen/lua/Options.hpp"
#include "haylen/lua/Runtime.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/Userdata.hpp"
#include "haylen/net/NetPlugin.hpp"
#include "net/Failures.hpp"
#include "net/PeerBinding.hpp"
#include "runtime/Owners.hpp"

namespace haylen::lua::net {

// Makes a lobby server with `newLobbyServer({maxLobbies = count, maxMembers = count, maxLobbiesPerPlayer = count, maxRequestsPerSecond = number, maxBytesPerSecond = bytes, maxFailedJoinsPerMinute = number, maxAddressFailedJoinsPerMinute = number, greetingTimeout = seconds, resumeWindow = seconds, owner = owner})`, which serves the peers that it is given until it closes or its owner ends, or the scripts of the app without one, whether or not a script holds it.
int LobbyServerBinding::newLobbyServer(lua_State* L) {
    haylen::net::LobbyServer::Options options;
    const std::optional<lua::Options> fields = lua::Options::find(L, 1, {kOptions});
    if (fields) {
        fields->read("maxLobbies", options.maxLobbies);
        fields->read("maxMembers", options.maxMembers);
        fields->read("maxLobbiesPerPlayer", options.maxLobbiesPerPlayer);
        fields->read("maxRequestsPerSecond", options.maxRequestsPerSecond);
        fields->read("maxBytesPerSecond", options.maxBytesPerSecond);
        fields->read("maxFailedJoinsPerMinute", options.maxFailedJoinsPerMinute);
        fields->read("maxAddressFailedJoinsPerMinute", options.maxAddressFailedJoinsPerMinute);
        fields->read("greetingTimeout", options.greetingTimeout);
        fields->read("resumeWindow", options.resumeWindow);
    }

    const int owner = lua::Owners::pushOwner(L, fields);
    std::shared_ptr<haylen::net::LobbyServer> server = lua::Runtime::getEngine(L).getService<haylen::net::NetPlugin>().createLobbyServer(options);
    lua::Owners::add(L, owner, std::make_shared<Release>(server));
    lua::Userdata::emplace<haylen::net::LobbyServer>(L, std::move(server));
    lua::Owners::hold(L, owner);
    return 1;
}

int LobbyServerBinding::addPeer(lua_State* L) {
    haylen::net::LobbyServer& server = lua::Userdata::check<haylen::net::LobbyServer>(L, 1);
    haylen::net::Peer peer = PeerBinding::take(L, 2);
    PeerBinding::getWatch(L).setCarrier(peer);
    server.addPeer(std::move(peer));
    return 0;
}

int LobbyServerBinding::stats(lua_State* L) {
    const haylen::net::LobbyServer::Stats figures = lua::Userdata::check<haylen::net::LobbyServer>(L, 1).getStats();
    lua_createtable(L, 0, 4);
    lua::Stack::push(L, figures.players);
    lua_setfield(L, -2, "players");
    lua::Stack::push(L, figures.lobbies);
    lua_setfield(L, -2, "lobbies");
    lua::Stack::push(L, figures.members);
    lua_setfield(L, -2, "members");
    lua::Stack::push(L, figures.relayedBytes);
    lua_setfield(L, -2, "relayedBytes");
    return 1;
}

int LobbyServerBinding::close(lua_State* L) {
    lua::Userdata::check<haylen::net::LobbyServer>(L, 1).close();
    return 0;
}

void LobbyServerBinding::addFunctions(lua_State* L) {
    lua_pushcfunction(L, (&lua::Binding::native<&Failures::coded<&newLobbyServer>>));
    lua_setfield(L, -2, "newLobbyServer");
}

void LobbyServerBinding::install(lua_State* L) {
    lua::ClassBuilder<haylen::net::LobbyServer>(L).function("addPeer", &lua::Binding::native<&Failures::coded<&addPeer>>).function("stats", &lua::Binding::native<&Failures::coded<&stats>>).function("close", &lua::Binding::native<&Failures::coded<&close>>).install();
}

} // namespace haylen::lua::net
