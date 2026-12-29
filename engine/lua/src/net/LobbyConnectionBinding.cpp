#include "net/LobbyConnectionBinding.hpp"

#include <stdexcept>
#include <string>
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

// Connects to a lobby server with `connectLobbies(name, {peer = peer, playerName = text, direct = flag, iceServers = {...}, localAddresses = flag, connectTimeout = seconds, owner = owner})`, which holds the peer from then on and lasts until it closes, its owner ends or the app stops.
int LobbyConnectionBinding::connectLobbies(lua_State* L) {
    const std::string name = lua::Stack::read<std::string>(L, 1);
    luaL_checktype(L, 2, LUA_TTABLE);
    const lua::Options fields(L, 2, {kOptions});
    haylen::net::LobbyConnection::Options options;
    fields.read("playerName", options.playerName);
    fields.read("direct", options.direct);
    options.iceServers = PeerBinding::readIceServers(L, fields);
    fields.read("localAddresses", options.localAddresses);
    fields.read("connectTimeout", options.connectTimeout);

    const lua::Owners::Listener owner = lua::Owners::readOwner(L, fields);
    if (!fields.push("peer")) {
        throw std::invalid_argument("The option \"peer\" of \"connectLobbies\" is missing. Give it the peer that reaches the lobby server, such as the one of \"newUdpSession\" or \"connectWebSocket\".");
    }

    haylen::net::Peer peer = PeerBinding::take(L, lua_gettop(L));
    lua::Userdata::emplace<haylen::net::LobbyConnection>(L, lua::Runtime::getEngine(L).getService<haylen::net::NetPlugin>().connectLobbies(name, std::move(peer), std::move(options), owner.lifetime));
    return 1;
}

int LobbyConnectionBinding::close(lua_State* L) {
    lua::Userdata::check<haylen::net::LobbyConnection>(L, 1).close();
    return 0;
}

int LobbyConnectionBinding::getState(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<haylen::net::LobbyConnection>(L, 1).getState());
    return 1;
}

int LobbyConnectionBinding::getMessage(lua_State* L) {
    lua::Stack::push(L, std::string_view(lua::Userdata::check<haylen::net::LobbyConnection>(L, 1).getMessage()));
    return 1;
}

void LobbyConnectionBinding::addFunctions(lua_State* L) {
    lua_pushcfunction(L, (&lua::Binding::native<&Failures::coded<&connectLobbies>>));
    lua_setfield(L, -2, "connectLobbies");
}

void LobbyConnectionBinding::install(lua_State* L) {
    lua::ClassBuilder<haylen::net::LobbyConnection>(L).function("close", &lua::Binding::native<&Failures::coded<&close>>).property("state", &lua::Binding::native<&Failures::coded<&getState>>).property("message", &lua::Binding::native<&Failures::coded<&getMessage>>).install();
}

} // namespace haylen::lua::net
