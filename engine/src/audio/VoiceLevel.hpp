#pragma once

#include <atomic>
#include <cstdint>

#include "audio/LevelRamp.hpp"
#include "haylen/audio/Effect.hpp"

namespace haylen::audio {

// The volume and the balance of a voice, which the mixer places before the other effects of the voice. The frame thread moves both once in a frame, and each channel glides there.
class VoiceLevel final : public Effect {
  public:
    // How long a channel glides to a new level.
    static constexpr float kGlideSeconds = 0.01F;

    // Gives the voice the volume and the pan from -1 to 1, which lowers the front channel away from it. A voice that was silent takes them at once, so its first sample already plays at its level.
    void place(float volume, float pan) noexcept;

    [[nodiscard]] float getTail() const noexcept override {
        return 0.0F;
    }

  private:
    // The levels of a voice on their way from the frame thread to the audio thread, which takes them as one word.
    struct Balance {
        float volume = 1.0F;
        float pan = 0.0F;
    };

    static_assert(std::atomic<Balance>::is_always_lock_free);

    void prepare(std::uint32_t sampleRate, std::uint32_t count) override;
    void process(const float* input, float* output, std::uint32_t frames) noexcept override;
    void takeChanges() noexcept;

    std::atomic<Balance> balance{Balance{}};

    // Set before the audio thread knows the effect.
    std::uint32_t channels = 0;
    std::uint32_t glideFrames = 0;

    // Audio thread state: the levels of the left, the right and every other channel, and whether the last frame that came in was silent.
    LevelRamp left{1.0F};
    LevelRamp right{1.0F};
    LevelRamp rest{1.0F};
    bool silent = true;
};

} // namespace haylen::audio
