#include "haylen/audio/Audio.hpp"

#include <stdexcept>

namespace haylen::audio {

Mixer& Audio::getMixer() {
    if (mixer == nullptr) {
        throw std::logic_error("The mixer plays only once the audio plugin started.");
    }

    return *mixer;
}

Mixer& Audio::openMixer(const Mixer::Setup& setup, core::JobSystem& jobs) {
    mixer = std::make_unique<Mixer>(setup, jobs);
    return *mixer;
}

void Audio::endMixer(core::JobSystem& jobs) {
    mixer = std::make_unique<Mixer>(Mixer::Setup{.device = false}, jobs);
    mixer->setHoldingPlays(true);
}

} // namespace haylen::audio
