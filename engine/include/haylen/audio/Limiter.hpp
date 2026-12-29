#pragma once

#include <atomic>
#include <cstdint>

#include "haylen/audio/Effect.hpp"

namespace haylen::core {
template <typename T> class TypeBuilder;
}

namespace haylen::audio {

// Keeps every sample under the threshold, so many loud sounds at once never clip and crackle. The gain drops at once to fit a peak and comes back toward 1 over the release time in seconds, and the threshold is a level in decibels, from -60 to 0, where 0 is full scale.
class Limiter final : public Effect {
  public:
    struct Settings {
        float threshold = -1.0F;
        float release = 0.1F;
    };

    explicit Limiter(const Settings& settings);

    // Describes the effect to the type registry, with its settings and how far its gain dropped as properties.
    static void describe(core::TypeBuilder<Limiter>& type);

    [[nodiscard]] float getThreshold() const noexcept {
        return threshold.load(std::memory_order_relaxed);
    }
    void setThreshold(float value);
    [[nodiscard]] float getRelease() const noexcept {
        return release.load(std::memory_order_relaxed);
    }
    void setRelease(float value);

    // Returns the decibels the gain took away at the end of the last block it processed, for meters.
    [[nodiscard]] float getReduction() const noexcept {
        return reductionOut.load(std::memory_order_relaxed);
    }

    [[nodiscard]] float getTail() const noexcept override {
        return 0.0F;
    }

  private:
    void prepare(std::uint32_t rate, std::uint32_t count) override;
    void process(const float* input, float* output, std::uint32_t frames) noexcept override;

    std::atomic<float> threshold{0.0F};
    std::atomic<float> release{0.0F};
    std::atomic<float> reductionOut{0.0F};

    // Audio thread state: the gain the last frame ended with.
    float sampleRate = 0.0F;
    std::uint32_t channels = 0;
    float gain = 1.0F;
};

} // namespace haylen::audio
