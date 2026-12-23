#pragma once

#include <lua.hpp>

#include <array>
#include <memory>
#include <string_view>

#include "haylen/lua/Type.hpp"
#include "haylen/net/LobbyServer.hpp"

namespace haylen::lua {

template <> struct Type<haylen::net::LobbyServer> {
    static constexpr const char* kName = "haylen.LobbyServer";
    using Storage = std::shared_ptr<haylen::net::LobbyServer>;
};

} // namespace haylen::lua

namespace haylen::lua::net {

// Installs the `LobbyServer` class, the meeting place that an app runs for the players of its game over the server peers that it hands it.
class LobbyServerBinding final {
  public:
    static void install(lua_State* L);

    // Sets `newLobbyServer` on the module table at the top of the stack.
    static void addFunctions(lua_State* L);

  private:
    static constexpr std::array<std::string_view, 7> kOptions{"maxLobbies", "maxMembers", "maxLobbiesPerPlayer", "maxRequestsPerSecond", "maxBytesPerSecond", "maxFailedJoinsPerMinute", "maxAddressFailedJoinsPerMinute"};

    static int newLobbyServer(lua_State* L);
    static int addPeer(lua_State* L);
    static int stats(lua_State* L);
    static int close(lua_State* L);
};

} // namespace haylen::lua::net
