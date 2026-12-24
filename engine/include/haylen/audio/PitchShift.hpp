#pragma once

#include <atomic>
#include <cstdint>
#include <memory>

#include "haylen/audio/Effect.hpp"

namespace haylen::core {
template <typename T> class TypeBuilder;
}

namespace haylen::audio {

class DelayLine;

// Raises or lowers the pitch by the semitones, from -24 to 24, and keeps the length of the sound. Two read heads cross a window of the input in seconds, from 0.01 to 0.2, at the speed of the new pitch and fade into each other, so a longer window smooths low sounds and a shorter one keeps drums tight. The shifted sound mixes at the wet level over the input at the dry level.
class PitchShift final : public Effect {
  public:
    struct Settings {
        float semitones = 0.0F;
        float window = 0.05F;
        float wet = 1.0F;
        float dry = 0.0F;
    };

    explicit PitchShift(const Settings& settings);
    ~PitchShift() override;

    // Describes the effect to the type registry, with its settings as properties.
    static void describe(core::TypeBuilder<PitchShift>& type);

    [[nodiscard]] float getSemitones() const noexcept {
        return semitones.load(std::memory_order_relaxed);
    }
    void setSemitones(float value);
    [[nodiscard]] float getWindow() const noexcept {
        return window.load(std::memory_order_relaxed);
    }
    void setWindow(float value);
    [[nodiscard]] float getWet() const noexcept {
        return wet.load(std::memory_order_relaxed);
    }
    void setWet(float value);
    [[nodiscard]] float getDry() const noexcept {
        return dry.load(std::memory_order_relaxed);
    }
    void setDry(float value);

    [[nodiscard]] float getTail() const noexcept override;

  private:
    static constexpr float kLongestWindow = 0.2F;

    void prepare(std::uint32_t mixerRate, std::uint32_t count) override;
    void process(const float* input, float* output, std::uint32_t frames) noexcept override;

    std::atomic<float> semitones{0.0F};
    std::atomic<float> window{0.0F};
    std::atomic<float> wet{0.0F};
    std::atomic<float> dry{0.0F};

    // Audio thread state: the line of the input and the place of the first read head in the window.
    float sampleRate = 0.0F;
    std::uint32_t channels = 0;
    std::unique_ptr<DelayLine> line;
    double phase = 0.0;
};

} // namespace haylen::audio
