#pragma once

#include <string_view>

#include "haylen/audio/Mixer.hpp"

namespace haylen::core {
class Engine;
}

namespace haylen::audio {

// The audio of the app: the mixer that every sound, video and theme plays through and its output. The built-in `AudioPlugin` provides it, and a plugin replaces it when it provides the service with a mixer of its own and the app chooses it, such as a plugin that mixes through another audio library, so every part of the engine plays through the chosen mixer.
class Audio {
  public:
    static constexpr std::string_view kService = "haylen.audio.Audio";

    Audio() = default;
    virtual ~Audio() = default;

    Audio(const Audio&) = delete;
    Audio& operator=(const Audio&) = delete;

    // Returns the mixer, which exists while its provider runs. Throws `std::logic_error` when the provider does not run.
    [[nodiscard]] virtual Mixer& getMixer() = 0;

    // Turns the sound that plays in the background off and on within what the app declared to the system.
    virtual void setBackground(core::Engine& engine, bool value) = 0;
};

} // namespace haylen::audio
