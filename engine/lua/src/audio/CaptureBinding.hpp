#pragma once

#include <array>
#include <memory>
#include <string_view>

#include "haylen/audio/Capture.hpp"
#include "haylen/lua/Type.hpp"

struct lua_State;

namespace haylen::lua {

template <> struct Type<haylen::audio::Capture> {
    static constexpr const char* kName = "haylen.AudioCapture";
    using Storage = std::shared_ptr<haylen::audio::Capture>;
};

} // namespace haylen::lua

namespace haylen::lua::audio {

// Installs `audio.openInput` and the `AudioCapture` class, an open recording of the audio input that a plugin of the microphone provides, whose samples arrive in an `AudioStream` that the script reads or plays.
class CaptureBinding final {
  public:
    static void install(lua_State* L);

    // Opens the input with `openInput({sampleRate, channels, processing, seconds, owner})`, which closes when its owner ends.
    static int openInput(lua_State* L);

  private:
    static constexpr std::array<std::string_view, 5> kInputFields{"sampleRate", "channels", "processing", "seconds", "owner"};

    static int close(lua_State* L);
    static int getStream(lua_State* L);
    static int getSampleRate(lua_State* L);
    static int getChannels(lua_State* L);
    static int getFailure(lua_State* L);
    static int isClosed(lua_State* L);
};

} // namespace haylen::lua::audio
