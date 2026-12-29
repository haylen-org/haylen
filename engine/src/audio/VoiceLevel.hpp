#pragma once

#include <miniaudio.h>

#include <atomic>
#include <cstdint>

#include "audio/LevelRamp.hpp"
#include "haylen/audio/Effect.hpp"

namespace haylen::audio {

// The volume, the balance and the fades of a voice, which the mixer places before the other effects of the voice. The frame thread asks for changes, and the mixing thread glides to them, so a change never leaves a step between two samples, also one that arrives while a block is being mixed.
class VoiceLevel final : public Effect {
  public:
    // How long a channel glides to a new level.
    static constexpr float kGlideSeconds = 0.01F;

    // Follows the sound of the voice, which outlives the effect, and opens from silence over the frames of the fade.
    VoiceLevel(ma_sound& value, std::uint32_t fadeInFrames) noexcept;

    // Gives the voice the volume and the pan from -1 to 1, which lowers the front channel away from it. A voice that was silent takes them at once, so its first sample already plays at its level.
    void place(float volume, float pan) noexcept;

    // Fades the voice out over the frames, from the level it has, and stops its sound once it is silent. A block longer than the fade fades to its end, so the sound stops right where it fell silent.
    void stop(std::uint32_t frames) noexcept;

    // Starts the sound again where it stopped and opens it over the frames, or takes back a stop that still fades.
    void resume(std::uint32_t frames) noexcept;

    [[nodiscard]] float getTail() const noexcept override {
        return 0.0F;
    }

  private:
    enum class State : std::uint8_t {
        Playing,
        Stopping,
        Stopped,
    };

    // The levels and the fades of a voice on their way from the frame thread to the mixing thread, which takes each as one word.
    struct Balance {
        float volume = 1.0F;
        float pan = 0.0F;
    };

    struct Fade {
        static constexpr std::uint32_t kNone = UINT32_MAX;

        float target = 1.0F;
        std::uint32_t frames = kNone;
    };

    static_assert(std::atomic<Balance>::is_always_lock_free && std::atomic<Fade>::is_always_lock_free);

    void prepare(std::uint32_t sampleRate, std::uint32_t count) override;
    void process(const float* input, float* output, std::uint32_t frames) noexcept override;
    void takeBalance() noexcept;
    void takeFade(std::uint32_t frames) noexcept;
    void halt() noexcept;
    void mix(const float* input, float* output, std::uint32_t frames) noexcept;

    ma_sound* sound;
    std::atomic<State> state{State::Playing};
    std::atomic<Balance> balance{Balance{}};
    std::atomic<Fade> asked{Fade{}};

    // Set before the mixing thread knows the effect.
    std::uint32_t channels = 0;
    std::uint32_t glideFrames = 0;

    // Mixing thread state: the opening of the fades, the levels of the left, the right and every other channel, the time of the sound at the last block, and whether the last frame that came in was silent.
    LevelRamp opening;
    LevelRamp left{1.0F};
    LevelRamp right{1.0F};
    LevelRamp rest{1.0F};
    ma_uint64 soundTime = 0;
    bool silent = true;
};

} // namespace haylen::audio
