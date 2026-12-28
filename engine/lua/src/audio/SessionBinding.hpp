#pragma once

#include <array>
#include <string_view>

#include "haylen/audio/SessionClient.hpp"

struct lua_State;

namespace haylen::lua::audio {

// The functions of `haylen.audio` that reach the audio session of the app through `haylen.audio.Session`, so a plugin that provides the session keeps them working, and that say which buses hold it.
class SessionBinding final {
  public:
    // Adds a request with `addSessionRequest(request, {owner})` and returns the connection that ends it.
    static int addSessionRequest(lua_State* L);

    // Asks the system for the sound that an interruption took with `endInterruptionAsync({owner, cancel})`, whose promise resolves once the voices play on and rejects with `denied` while the system keeps the sound.
    static int endInterruptionAsync(lua_State* L);

    // Returns the session that the requests combine into as a table.
    static int session(lua_State* L);

    static int setBusSession(lua_State* L);
    static int busSession(lua_State* L);

  private:
    static constexpr std::array<std::string_view, 5> kRequestFields{"category", "mixWithOthers", "record", "voice", "yield"};

    [[nodiscard]] static haylen::audio::SessionClient getClient(lua_State* L);
};

} // namespace haylen::lua::audio
