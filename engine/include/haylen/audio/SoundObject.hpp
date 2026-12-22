#pragma once

#include "haylen/audio/Sound.hpp"
#include "haylen/audio/SoundClient.hpp"

namespace haylen::audio {

// A sound of the engine as an object of the contract, which the calls of `haylen.audio.Mixer` take, such as `play` and `setLimit`. It lets go of its reference once it goes, while a mixer keeps a reference of its own for as long as it plays the sound, so a part of the engine keeps one for a sound that it plays often and makes one on the spot for a single play.
class SoundObject final {
  public:
    SoundObject() = default;

    // Lends the sound, and throws `std::invalid_argument` for an empty sound.
    explicit SoundObject(const Sound& sound);
    ~SoundObject();

    SoundObject(SoundObject&& other) noexcept;
    SoundObject& operator=(SoundObject&& other) noexcept;
    SoundObject(const SoundObject&) = delete;
    SoundObject& operator=(const SoundObject&) = delete;

    [[nodiscard]] const SoundClient& getClient() const noexcept {
        return client;
    }

    // Returns the sound of the engine behind an object of the contract, or an empty sound for a sound of another implementation, such as the sound of a plugin.
    [[nodiscard]] static Sound find(const SoundClient& sound) noexcept;

  private:
    SoundClient client;
};

} // namespace haylen::audio
