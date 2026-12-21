#pragma once

#include <array>
#include <memory>
#include <string>
#include <string_view>

#include "haylen/lua/Type.hpp"
#include "haylen/platform/AudioStream.hpp"

struct lua_State;

namespace haylen::lua {

template <> struct Type<haylen::platform::AudioStream> {
    static constexpr const char* kName = "haylen.AudioStream";
    using Storage = std::shared_ptr<haylen::platform::AudioStream>;
};

} // namespace haylen::lua

namespace haylen::lua::platform {

// Installs the classes that the handles of plugins return for the streams their native parts open: the `ExternalTexture` of a video stream, which keeps its texture current and announces every frame, and the `AudioStream`, which plays as a voice of `haylen.audio` and hands out its newest samples.
class StreamsBinding final {
  public:
    static void install(lua_State* L);

    // Pushes the external texture of the video stream `name` of the plugin, or the audio stream, or `nil` while its native part has not opened it. The engine keeps the texture of a video stream current from then on, until the app stops.
    static void pushVideoStream(lua_State* L, const std::string& plugin, const std::string& name);
    static void pushAudioStream(lua_State* L, const std::string& plugin, const std::string& name);

  private:
    // Streams play as they arrive, so their voices take no loop, start time or pitch.
    static constexpr std::array<std::string_view, 14> kPlayFields{"bus", "volume", "pan", "lowFrequencySend", "fadeIn", "x", "y", "position", "velocity", "direction", "cone", "processMode", "effects", "panningModel"};

    static int play(lua_State* L);
    static int read(lua_State* L);
    static int getSampleRate(lua_State* L);
    static int getChannels(lua_State* L);
    static int getUnderruns(lua_State* L);
};

} // namespace haylen::lua::platform
