#pragma once

#include <lua.hpp>

#include <array>
#include <memory>
#include <string_view>

#include "haylen/lua/Type.hpp"
#include "haylen/net/LobbyConnection.hpp"

namespace haylen::lua {

template <> struct Type<haylen::net::LobbyConnection> {
    static constexpr const char* kName = "haylen.LobbyConnection";
    using Storage = std::shared_ptr<haylen::net::LobbyConnection>;
};

} // namespace haylen::lua

namespace haylen::lua::net {

// Installs the `LobbyConnection` class, the connection of the player to a lobby server, whose lobbies and peers an app then reaches by the name that it gave the connection.
class LobbyConnectionBinding final {
  public:
    static void install(lua_State* L);

    // Sets `connectLobbies` on the module table at the top of the stack.
    static void addFunctions(lua_State* L);

  private:
    static constexpr std::array<std::string_view, 7> kOptions{"peer", "playerName", "direct", "iceServers", "localAddresses", "connectTimeout", "owner"};

    static int connectLobbies(lua_State* L);
    static int close(lua_State* L);
    static int getState(lua_State* L);
    static int getMessage(lua_State* L);
};

} // namespace haylen::lua::net
