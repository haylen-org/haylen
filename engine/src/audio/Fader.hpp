#pragma once

#include <atomic>
#include <cstdint>

#include "audio/LevelRamp.hpp"
#include "haylen/audio/Effect.hpp"

namespace haylen::audio {

// The volume and the mute of a bus, which the mixer places before the effects of the bus. It multiplies the samples without clipping them, so a limiter after it hears the whole wave.
class Fader final : public Effect {
  public:
    // How long the volume glides to a change that names no fade.
    static constexpr float kGlideSeconds = 0.01F;

    Fader(float volume, bool mute) noexcept;

    // Moves the volume to the target over the seconds, from wherever it is. Without seconds it glides, unless the bus was silent, where no step is heard and the first sound already plays at the new volume.
    void fadeTo(float target, float seconds) noexcept;
    void setMuted(bool value) noexcept;

    [[nodiscard]] float getTail() const noexcept override {
        return 0.0F;
    }

  private:
    // A fade on its way from the frame thread to the audio thread, which takes it as one word.
    struct Fade {
        static constexpr std::uint32_t kNone = UINT32_MAX;

        float target = 1.0F;
        std::uint32_t frames = kNone;
    };

    static_assert(std::atomic<Fade>::is_always_lock_free);

    void prepare(std::uint32_t rate, std::uint32_t count) override;
    void process(const float* input, float* output, std::uint32_t frames) noexcept override;
    void takeChanges() noexcept;

    std::atomic<Fade> asked{Fade{}};
    std::atomic<bool> muted;

    // Set before the audio thread knows the effect.
    std::uint32_t sampleRate = 0;
    std::uint32_t channels = 0;

    // Audio thread state: the levels, and whether the last frame that came in was silent.
    LevelRamp level;
    LevelRamp opening;
    bool silent = true;
};

} // namespace haylen::audio
