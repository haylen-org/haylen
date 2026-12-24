#pragma once

#include <atomic>
#include <cstdint>
#include <memory>
#include <vector>

#include "haylen/audio/Effect.hpp"

namespace haylen::core {
template <typename T> class TypeBuilder;
}

namespace haylen::audio {

class DelayLine;

// Sweeps a comb of notches up and down the spectrum with one copy of the sound a few milliseconds late. The copy reads the input after the delay in seconds, from 0.0005 to 0.01, which a slow wave at the rate in hertz, from 0.01 to 10, moves by up to the depth in seconds, from 0 to 0.005, and the feedback, from -0.95 to 0.95, sends the copy through again, which sharpens the notches. The copy mixes at the wet level over the input at the dry level.
class Flanger final : public Effect {
  public:
    struct Settings {
        float rate = 0.25F;
        float depth = 0.002F;
        float delay = 0.002F;
        float feedback = 0.5F;
        float wet = 0.7F;
        float dry = 0.7F;
    };

    explicit Flanger(const Settings& settings);
    ~Flanger() override;

    // Describes the effect to the type registry, with its settings as properties.
    static void describe(core::TypeBuilder<Flanger>& type);

    [[nodiscard]] float getRate() const noexcept {
        return rate.load(std::memory_order_relaxed);
    }
    void setRate(float value);
    [[nodiscard]] float getDepth() const noexcept {
        return depth.load(std::memory_order_relaxed);
    }
    void setDepth(float value);
    [[nodiscard]] float getDelay() const noexcept {
        return delay.load(std::memory_order_relaxed);
    }
    void setDelay(float value);
    [[nodiscard]] float getFeedback() const noexcept {
        return feedback.load(std::memory_order_relaxed);
    }
    void setFeedback(float value);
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
    // The longest delay in seconds that a delay and a depth reach together, and the level of the feedback at which its tail ends.
    static constexpr float kLongest = 0.015F;
    static constexpr float kSilence = 0.001F;

    void prepare(std::uint32_t mixerRate, std::uint32_t count) override;
    void process(const float* input, float* output, std::uint32_t frames) noexcept override;

    std::atomic<float> rate{0.0F};
    std::atomic<float> depth{0.0F};
    std::atomic<float> delay{0.0F};
    std::atomic<float> feedback{0.0F};
    std::atomic<float> wet{0.0F};
    std::atomic<float> dry{0.0F};

    // Audio thread state: the line of the input, the frame that joins it with the feedback and the place on the slow wave.
    float sampleRate = 0.0F;
    std::uint32_t channels = 0;
    std::unique_ptr<DelayLine> line;
    std::vector<float> fed;
    double phase = 0.0;
};

} // namespace haylen::audio
