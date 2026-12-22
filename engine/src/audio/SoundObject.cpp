#include "haylen/audio/SoundObject.hpp"

#include <stdexcept>
#include <utility>

#include "audio/LentSound.hpp"

namespace haylen::audio {

SoundObject::SoundObject(const Sound& sound) {
    if (!sound.isValid()) {
        throw std::invalid_argument("An empty sound cannot reach a mixer.");
    }

    client = LentSound::lend(sound);
}

SoundObject::~SoundObject() {
    if (client.isPresent()) {
        client.release();
    }
}

SoundObject::SoundObject(SoundObject&& other) noexcept : client(std::exchange(other.client, SoundClient())) {}

SoundObject& SoundObject::operator=(SoundObject&& other) noexcept {
    if (this != &other) {
        if (client.isPresent()) {
            client.release();
        }

        client = std::exchange(other.client, SoundClient());
    }

    return *this;
}

Sound SoundObject::find(const SoundClient& sound) noexcept {
    return LentSound::find(sound);
}

} // namespace haylen::audio
