#pragma once

#include <array>
#include <cstddef>
#include <memory>
#include <span>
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

namespace haylen::lua::audio {

// Installs `audio.newStream` and the `AudioStream` class, which plays samples that arrive while it plays as a voice and hands out its newest samples: the samples that a script makes, such as a synthesizer, or those that the native part of a plugin pushes, such as a microphone.
class AudioStreamBinding final {
  public:
    static void install(lua_State* L);

    // Makes a stream that the script pushes into with `newStream({sampleRate, channels, capacity})`.
    static int newStream(lua_State* L);

  private:
    static constexpr std::array<std::string_view, 3> kStreamFields{"sampleRate", "channels", "capacity"};

    // Streams play as they arrive, so their voices take no loop, start time or pitch.
    static constexpr std::array<std::string_view, 15> kPlayFields{"bus", "volume", "pan", "lowFrequencySend", "fadeIn", "x", "y", "position", "velocity", "direction", "cone", "falloff", "processMode", "effects", "panningModel"};

    // A stream holds at most ten minutes of 8 channels at 192 kHz, which bounds what one number of a script asks for.
    static constexpr std::size_t kMaxSamples = std::size_t{192000} * 8 * 600;

    // Returns the samples of a float buffer or of a data view of floats at the stack index.
    [[nodiscard]] static std::span<const float> readSamples(lua_State* L, int index);

    static int play(lua_State* L);
    static int push(lua_State* L);
    static int read(lua_State* L);
    static int getSampleRate(lua_State* L);
    static int getChannels(lua_State* L);
    static int getCapacity(lua_State* L);
    static int getBuffered(lua_State* L);
    static int getUnderruns(lua_State* L);
};

} // namespace haylen::lua::audio
