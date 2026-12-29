#pragma once

#include <lua.hpp>

#include <array>
#include <cstdint>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/core/Variant.hpp"
#include "haylen/lua/Promise.hpp"
#include "haylen/lua/Type.hpp"
#include "haylen/net/Lobby.hpp"
#include "haylen/net/MatchmakerClient.hpp"

namespace haylen::lua {

template <> struct Type<haylen::net::Lobby> {
    static constexpr const char* kName = "haylen.Lobby";
    using Storage = std::shared_ptr<haylen::net::Lobby>;
};

} // namespace haylen::lua

namespace haylen::lua::net {

// Installs the `Lobby` class, the place of the player in a lobby of a matchmaker that a plugin added, which a script reads once in each step as it reads its peer.
class LobbyBinding final {
  public:
    static void install(lua_State* L);

    // Sets `hostLobby`, `joinLobby` and `findLobbiesAsync` on the module table at the top of the stack.
    static void addFunctions(lua_State* L);

  private:
    // A copy of a lobby that a search found, which outlives the answer of the matchmaker until the coroutine that awaits it resumes.
    struct Found {
        std::string id;
        std::uint32_t memberCount = 0;
        std::uint32_t maxMembers = 0;
        haylen::core::Variant data;
    };

    static constexpr std::array<std::string_view, 4> kHostOptions{"maxMembers", "visibility", "data", "owner"};
    static constexpr std::array<std::string_view, 1> kFindOptions{"filter"};

    static int hostLobby(lua_State* L);
    static int joinLobby(lua_State* L);
    static int findLobbiesAsync(lua_State* L);
    static void settle(const lua::Promise& promise, const haylen::net::MatchmakerClient::Found& found);
    static void pushFound(lua_State* L, const std::vector<Found>& lobbies);
    static int receive(lua_State* L);
    static int replaceData(lua_State* L);
    static int close(lua_State* L);
    static int getState(lua_State* L);
    static int getId(lua_State* L);
    static int getInviteCode(lua_State* L);
    static int getOwner(lua_State* L);
    static int getLocalMember(lua_State* L);
    static int getMaxMembers(lua_State* L);
    static int getData(lua_State* L);
    static int getMembers(lua_State* L);
    static int getFailure(lua_State* L);
};

} // namespace haylen::lua::net
