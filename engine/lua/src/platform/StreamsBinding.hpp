#pragma once

#include <string>

struct lua_State;

namespace haylen::lua::platform {

// Installs the classes that the handles of plugins return for the streams their native parts open: the `ExternalTexture` of a video stream, which keeps its texture current and announces every frame, and the `AudioStream` of `haylen.audio`, which plays as a voice and hands out its newest samples.
class StreamsBinding final {
  public:
    static void install(lua_State* L);

    // Pushes the external texture of the video stream `name` of the plugin, or the audio stream, or `nil` while its native part has not opened it. The engine keeps the texture of a video stream current from then on, until the app stops.
    static void pushVideoStream(lua_State* L, const std::string& plugin, const std::string& name);
    static void pushAudioStream(lua_State* L, const std::string& plugin, const std::string& name);
};

} // namespace haylen::lua::platform
