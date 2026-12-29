#pragma once

#include <lua.hpp>

#include <array>
#include <memory>
#include <string_view>

#include "haylen/lua/Type.hpp"
#include "haylen/net/MatchReplay.hpp"

namespace haylen::lua {

template <> struct Type<haylen::net::MatchReplay> {
    static constexpr const char* kName = "haylen.MatchReplay";
    using Storage = std::shared_ptr<haylen::net::MatchReplay>;
};

} // namespace haylen::lua

namespace haylen::lua::net {

// Installs the `MatchReplay` class, which plays the recording of a match without a network, and the functions of `haylen.net` that simulate a worse network, read the connection to every player and record what a peer hears and sends.
class PeerToolsBinding final {
  public:
    static void install(lua_State* L);

    // Sets `setConditions`, `conditions`, `connections` and `newReplay` on the module table at the top of the stack.
    static void addFunctions(lua_State* L);

    // The methods of the `Peer` class that record it.
    static int startRecording(lua_State* L);
    static int stopRecording(lua_State* L);

  private:
    static constexpr std::array<std::string_view, 4> kConditions{"latency", "jitter", "loss", "bandwidth"};
    static constexpr std::array<std::string_view, 1> kRecordingOptions{"maxBytes"};

    static int setConditions(lua_State* L);
    static int conditions(lua_State* L);
    static int connections(lua_State* L);
    static int newReplay(lua_State* L);
    static int addPeer(lua_State* L);
    static int advance(lua_State* L);
    static int receiveSent(lua_State* L);
    static int getTime(lua_State* L);
    static int getDuration(lua_State* L);
    static int isFinished(lua_State* L);
};

} // namespace haylen::lua::net
