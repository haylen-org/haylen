#include "audio/LentSound.hpp"

#include <atomic>
#include <utility>

#include "audio/LentSoundStream.hpp"

namespace haylen::audio {

LentSound::LentSound(Sound lent) noexcept : sound(std::move(lent)) {}

// The receiver owns the lent object from here on and ends it with `release`.
SoundClient LentSound::lend(Sound sound) {
    auto* lent = new LentSound(std::move(sound));
    return lent->getClient();
}

Sound LentSound::find(SoundClient sound) noexcept {
    const auto* lent = dynamic_cast<const LentSound*>(SoundProvider::findProvider(sound.getObject()));
    return lent != nullptr ? lent->sound : Sound();
}

SoundClient::Info LentSound::getInfo() noexcept {
    return {.sampleRate = sound.getSampleRate(), .channels = sound.getChannels(), .frames = sound.getFrameCount(), .streamed = sound.isStreamed(), .next = nullptr};
}

SoundStreamClient LentSound::open() {
    return LentSoundStream::lend(sound.open());
}

// Every reference is the same object, which counts them, so sharing allocates nothing and the last release ends it.
SoundClient LentSound::share() noexcept {
    references.fetch_add(1, std::memory_order_relaxed);
    return getClient();
}

void LentSound::release() noexcept {
    if (references.fetch_sub(1, std::memory_order_acq_rel) == 1) {
        delete this;
    }
}

} // namespace haylen::audio
