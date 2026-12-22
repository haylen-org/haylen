#pragma once

#include <array>
#include <string_view>

#include "haylen/audio/Mixer.hpp"
#include "haylen/audio/SessionClient.hpp"

struct lua_State;

namespace haylen::lua::audio {

// The functions of `haylen.audio` that reach the audio session of the app through `haylen.audio.Session`, so a plugin that provides the session keeps them working, and that say which buses hold it.
class SessionBinding final {
  public:
    // Adds a request with `addSessionRequest(request, {owner})` and returns the connection that ends it.
    static int addSessionRequest(lua_State* L);

    // Returns the session that the requests combine into as a table.
    static int session(lua_State* L);

    static int setBusSession(lua_State* L);
    static int busSession(lua_State* L);

  private:
    static constexpr std::array<std::string_view, 5> kRequestFields{"category", "mixWithOthers", "record", "voice", "yield"};

    [[nodiscard]] static haylen::audio::SessionClient getClient(lua_State* L);
    [[nodiscard]] static haylen::audio::Mixer& getMixer(lua_State* L);
};

} // namespace haylen::lua::audio
