#pragma once

#include <memory>
#include <string_view>

#include "haylen/audio/Mixer.hpp"

namespace haylen::core {
class Engine;
class JobSystem;
} // namespace haylen::core

namespace haylen::audio {

// The audio of the app: the mixer that every sound, video and theme plays through and its output. The built-in `AudioPlugin` provides it, and a plugin replaces it when it provides the service with a mixer of its own and the app chooses it, such as a plugin that mixes through another audio library, so every part of the engine plays through the chosen mixer.
class Audio {
  public:
    static constexpr std::string_view kService = "haylen.audio.Audio";

    Audio() = default;
    virtual ~Audio() = default;

    Audio(const Audio&) = delete;
    Audio& operator=(const Audio&) = delete;

    // Returns the mixer. Once its provider stopped it is a mixer that ended, without an output and without the voices of the app, so what still stops a voice or lets go of a sound then does nothing. Throws `std::logic_error` before the provider started.
    [[nodiscard]] Mixer& getMixer();

    // Turns the sound that plays in the background off and on within what the app declared to the system.
    virtual void setBackground(core::Engine& engine, bool value) = 0;

  protected:
    // Opens the mixer of the app, which the provider does as it starts.
    Mixer& openMixer(const Mixer::Setup& setup, core::JobSystem& jobs);

    // Ends the mixer with its output and its voices, which the provider does as it stops.
    void endMixer(core::JobSystem& jobs);

  private:
    std::unique_ptr<Mixer> mixer;
};

} // namespace haylen::audio
