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

// Thickens the sound with three copies of it that drift in time, as several players of one part do. Each copy reads the input after the delay in seconds, from 0.005 to 0.05, which a slow wave at the rate in hertz, from 0.01 to 10, moves by up to the depth in seconds, from 0 to 0.01, and each channel hears the copies at other places of the wave, which widens the sound. The copies mix at the wet level over the input at the dry level.
class Chorus final : public Effect {
  public:
    struct Settings {
        float rate = 0.8F;
        float depth = 0.003F;
        float delay = 0.02F;
        float wet = 0.5F;
        float dry = 1.0F;
    };

    explicit Chorus(const Settings& settings);
    ~Chorus() override;

    // Describes the effect to the type registry, with its settings as properties.
    static void describe(core::TypeBuilder<Chorus>& type);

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
    // The copies that drift, and the longest delay in seconds that a delay and a depth reach together.
    static constexpr std::uint32_t kCopies = 3;
    static constexpr float kLongest = 0.06F;

    void prepare(std::uint32_t mixerRate, std::uint32_t count) override;
    void process(const float* input, float* output, std::uint32_t frames) noexcept override;

    std::atomic<float> rate{0.0F};
    std::atomic<float> depth{0.0F};
    std::atomic<float> delay{0.0F};
    std::atomic<float> wet{0.0F};
    std::atomic<float> dry{0.0F};

    // Audio thread state: the line of the input and the place on the slow wave.
    float sampleRate = 0.0F;
    std::uint32_t channels = 0;
    std::unique_ptr<DelayLine> line;
    double phase = 0.0;
};

} // namespace haylen::audio
