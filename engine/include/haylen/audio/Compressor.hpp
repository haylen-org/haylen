#pragma once

#include <atomic>
#include <cstdint>

#include "haylen/audio/Effect.hpp"

namespace haylen::core {
template <typename T> class TypeBuilder;
}

namespace haylen::audio {

// Turns down the sound above a threshold, so loud and quiet parts sit closer together. Above the threshold in decibels, from -60 to 0, the level grows by 1 decibel for every `ratio` decibels of the input, a ratio from 1 to 20, and the knee in decibels, from 0 to 24, bends into that slope smoothly. The gain falls over the attack time and comes back over the release time, both in seconds, and the makeup gain in decibels, from 0 to 24, lifts the result. The loudest channel of each frame sets the gain of every channel, so the stereo image stays where it is.
class Compressor final : public Effect {
  public:
    struct Settings {
        float threshold = -24.0F;
        float ratio = 4.0F;
        float knee = 6.0F;
        float attack = 0.01F;
        float release = 0.15F;
        float makeup = 0.0F;
    };

    explicit Compressor(const Settings& settings);

    // Describes the effect to the type registry, with its settings and how far its gain dropped as properties.
    static void describe(core::TypeBuilder<Compressor>& type);

    [[nodiscard]] float getThreshold() const noexcept {
        return threshold.load(std::memory_order_relaxed);
    }
    void setThreshold(float value);
    [[nodiscard]] float getRatio() const noexcept {
        return ratio.load(std::memory_order_relaxed);
    }
    void setRatio(float value);
    [[nodiscard]] float getKnee() const noexcept {
        return knee.load(std::memory_order_relaxed);
    }
    void setKnee(float value);
    [[nodiscard]] float getAttack() const noexcept {
        return attack.load(std::memory_order_relaxed);
    }
    void setAttack(float value);
    [[nodiscard]] float getRelease() const noexcept {
        return release.load(std::memory_order_relaxed);
    }
    void setRelease(float value);
    [[nodiscard]] float getMakeup() const noexcept {
        return makeup.load(std::memory_order_relaxed);
    }
    void setMakeup(float value);

    // Returns the decibels the gain took away at the end of the last block it processed, for meters.
    [[nodiscard]] float getReduction() const noexcept {
        return reductionOut.load(std::memory_order_relaxed);
    }

    [[nodiscard]] float getTail() const noexcept override {
        return 0.0F;
    }

  private:
    // Returns the decibels that the curve of the compressor takes from an input level in decibels.
    [[nodiscard]] static float reductionOf(float level, float limit, float slope, float width) noexcept;

    void prepare(std::uint32_t rate, std::uint32_t count) override;
    void process(const float* input, float* output, std::uint32_t frames) noexcept override;

    std::atomic<float> threshold{0.0F};
    std::atomic<float> ratio{0.0F};
    std::atomic<float> knee{0.0F};
    std::atomic<float> attack{0.0F};
    std::atomic<float> release{0.0F};
    std::atomic<float> makeup{0.0F};
    std::atomic<float> reductionOut{0.0F};

    // Audio thread state: the decibels the gain took away at the end of the last frame.
    float sampleRate = 0.0F;
    std::uint32_t channels = 0;
    float reduction = 0.0F;
};

} // namespace haylen::audio
