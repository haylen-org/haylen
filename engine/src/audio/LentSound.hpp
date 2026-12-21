#pragma once

#include <atomic>
#include <cstdint>

#include "haylen/audio/Sound.hpp"
#include "haylen/audio/SoundClient.hpp"
#include "haylen/audio/SoundProvider.hpp"
#include "haylen/audio/SoundStreamClient.hpp"

namespace haylen::audio {

// A sound of the engine lent through `haylen.audio.Sound`, such as a sound asset that a script or a plugin plays through the mixer of the contract, which keeps the sound until the receiver releases it.
class LentSound final : public SoundProvider {
  public:
    // Lends the sound and returns the client of the lent object, which the receiver releases once.
    [[nodiscard]] static SoundClient lend(Sound sound);

    // Returns the sound of the engine behind a lent sound, or an empty sound for a sound of another implementation.
    [[nodiscard]] static Sound find(SoundClient sound) noexcept;

    [[nodiscard]] SoundClient::Info getInfo() noexcept override;
    [[nodiscard]] SoundStreamClient open() override;
    [[nodiscard]] SoundClient share() noexcept override;
    void release() noexcept override;

  private:
    explicit LentSound(Sound lent) noexcept;

    Sound sound;
    std::atomic<std::uint32_t> references{1};
};

} // namespace haylen::audio
