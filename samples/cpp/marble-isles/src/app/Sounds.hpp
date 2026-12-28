#pragma once

#include <array>
#include <cstddef>
#include <string_view>

#include "haylen/audio/Mixer.hpp"
#include "haylen/audio/Sound.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/Engine.hpp"
#include "haylen/core/Plugin.hpp"
#include "haylen/core/PluginDefinition.hpp"

namespace marble {

// The sounds of the game by what they mean, the rolling of the marble and the music. It is a plugin of the app, so every scene and page finds it as a service of the engine.
class Sounds final : public haylen::core::Plugin {
  public:
    static constexpr std::string_view kService = "marble.sounds.Sounds";

    enum class Cue : std::size_t {
        Press,
        Coin,
        Hop,
        Land,
        Bump,
        Checkpoint,
        Fall,
        Finish,
        Star,
    };

    void define(haylen::core::PluginDefinition& definition) override;
    void start(haylen::core::Engine& engine) override;

    // Loads the cues, which the app asks for once its content is on the device.
    void loadCues();
    void play(Cue cue, float volume = 1.0F, float pitch = 1.0F);

    // Lets the marble sound as fast as it rolls, from 0 for a marble that lies still or flies to 1.
    void roll(float share);
    void playMusic(std::string_view name);

  private:
    // The files of the cues in their order.
    static constexpr std::array<std::string_view, 9> kFiles{"press", "coin", "hop", "land", "bump", "checkpoint", "fall", "finish", "star"};

    [[nodiscard]] haylen::audio::Mixer& getMixer() const;
    [[nodiscard]] haylen::audio::Sound load(std::string_view name) const;

    HaylenObject audioObject{};
    haylen::core::Engine* app = nullptr;
    std::array<haylen::audio::Sound, kFiles.size()> cues;
    haylen::audio::Sound rolling;
    haylen::audio::Mixer::VoiceId rollingVoice = 0;
};

} // namespace marble
