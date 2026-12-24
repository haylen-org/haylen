#pragma once

#include <atomic>
#include <cstdint>

#include "haylen/audio/Effect.hpp"

namespace haylen::core {
template <typename T> class TypeBuilder;
}

namespace haylen::audio {

// Sets the volume, a level from 0 to 16 where 1 keeps the input, and the pan from -1 for the left to 1 for the right, which keeps the level of the middle at equal power and moves only the first two channels. A change glides across one block, so it never clicks.
class Gain final : public Effect {
  public:
    struct Settings {
        float volume = 1.0F;
        float pan = 0.0F;
    };

    explicit Gain(const Settings& settings);

    // Describes the effect to the type registry, with its settings as properties.
    static void describe(core::TypeBuilder<Gain>& type);

    [[nodiscard]] float getVolume() const noexcept {
        return volume.load(std::memory_order_relaxed);
    }
    void setVolume(float value);
    [[nodiscard]] float getPan() const noexcept {
        return pan.load(std::memory_order_relaxed);
    }
    void setPan(float value);

    [[nodiscard]] float getTail() const noexcept override {
        return 0.0F;
    }

  private:
    // The levels of the left, the right and every other channel that the volume and the pan ask for.
    struct Levels {
        float left = 1.0F;
        float right = 1.0F;
        float center = 1.0F;
    };

    [[nodiscard]] Levels getLevels() const noexcept;

    void prepare(std::uint32_t rate, std::uint32_t count) override;
    void process(const float* input, float* output, std::uint32_t frames) noexcept override;

    std::atomic<float> volume{0.0F};
    std::atomic<float> pan{0.0F};

    // Audio thread state: the levels the last block ended with.
    std::uint32_t channels = 0;
    float left = 1.0F;
    float right = 1.0F;
    float center = 1.0F;
};

} // namespace haylen::audio
