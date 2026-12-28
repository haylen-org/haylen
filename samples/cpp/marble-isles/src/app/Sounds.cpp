#include "app/Sounds.hpp"

#include <algorithm>
#include <format>
#include <memory>

#include "haylen/assets/Manager.hpp"
#include "haylen/audio/Audio.hpp"

namespace marble {

using haylen::audio::Audio;
using haylen::audio::Mixer;
using haylen::audio::Sound;

void Sounds::define(haylen::core::PluginDefinition& definition) {
    definition.setId("marble.sounds");
    definition.setName("Sounds of Haylen Marble");
    definition.setVersion("1.0.0");
    definition.require(Audio::kService, audioObject);
    definition.provide(*this);
}

void Sounds::start(haylen::core::Engine& engine) {
    app = &engine;
}

void Sounds::loadCues() {
    std::ranges::transform(kFiles, cues.begin(), [this](std::string_view file) { return load(file); });
    rolling = load("roll");
}

Sound Sounds::load(std::string_view name) const {
    return Sound(app->getAssets().load<std::shared_ptr<haylen::audio::SoundData>>("sound", std::format("audio/{}.ogg", name)));
}

Mixer& Sounds::getMixer() const {
    return app->getService<Audio>().getMixer();
}

void Sounds::play(Cue cue, float volume, float pitch) {
    const bool isUi = cue == Cue::Press;
    getMixer().play(cues[static_cast<std::size_t>(cue)], {.bus = isUi ? Mixer::kUi : Mixer::kSfx, .volume = volume, .pitch = pitch, .pitchVariation = cue == Cue::Coin ? 0.0F : 0.05F});
}

void Sounds::roll(float share) {
    Mixer& mixer = getMixer();
    if (share <= 0.0F) {
        mixer.stop(rollingVoice, 0.08F);
        rollingVoice = 0;
        return;
    }

    if (!mixer.isActive(rollingVoice)) {
        rollingVoice = mixer.play(rolling, {.volume = 0.0F, .loop = true});
    }
    mixer.setVolume(rollingVoice, 0.75F * share);
    mixer.setPitch(rollingVoice, 0.65F + 0.75F * share);
}

void Sounds::playMusic(std::string_view name) {
    getMixer().playMusic(load(name), {.volume = 0.6F, .fade = 1.2F});
}

} // namespace marble
