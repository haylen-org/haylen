#pragma once

#include <atomic>
#include <cstdint>
#include <vector>

#include "haylen/audio/Effect.hpp"

namespace haylen::core {
template <typename T> class TypeBuilder;
}

namespace haylen::audio {

// Makes the sound coarse as early digital hardware did. The bits, from 1 to 24, set how many levels each sample keeps, and the downsample factor, from 1 to 64, holds each sample for that many frames of the mixer, which folds high tones down into harsh ones. The crushed sound mixes at the wet level over the input at the dry level.
class Bitcrusher final : public Effect {
  public:
    struct Settings {
        float bits = 8.0F;
        float downsample = 4.0F;
        float wet = 1.0F;
        float dry = 0.0F;
    };

    explicit Bitcrusher(const Settings& settings);

    // Describes the effect to the type registry, with its settings as properties.
    static void describe(core::TypeBuilder<Bitcrusher>& type);

    [[nodiscard]] float getBits() const noexcept {
        return bits.load(std::memory_order_relaxed);
    }
    void setBits(float value);
    [[nodiscard]] float getDownsample() const noexcept {
        return downsample.load(std::memory_order_relaxed);
    }
    void setDownsample(float value);
    [[nodiscard]] float getWet() const noexcept {
        return wet.load(std::memory_order_relaxed);
    }
    void setWet(float value);
    [[nodiscard]] float getDry() const noexcept {
        return dry.load(std::memory_order_relaxed);
    }
    void setDry(float value);

    [[nodiscard]] float getTail() const noexcept override {
        return 0.0F;
    }

  private:
    void prepare(std::uint32_t rate, std::uint32_t count) override;
    void process(const float* input, float* output, std::uint32_t frames) noexcept override;

    std::atomic<float> bits{0.0F};
    std::atomic<float> downsample{0.0F};
    std::atomic<float> wet{0.0F};
    std::atomic<float> dry{0.0F};

    // Audio thread state: the samples that each channel holds and the frames until the next one.
    std::uint32_t channels = 0;
    std::vector<float> held;
    float hold = 1.0F;
};

} // namespace haylen::audio
