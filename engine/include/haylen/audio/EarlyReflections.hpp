#pragma once

#include <array>
#include <atomic>
#include <cstddef>
#include <cstdint>
#include <vector>

#include "haylen/audio/Effect.hpp"

namespace haylen::core {
template <typename T> class TypeBuilder;
}

namespace haylen::audio {

// The first echoes of a room, the few reflections off its walls that reach the ear before the reverberation thickens, which tell how large the room is. The reflections arrive within the time that sound takes to cross the room twice, the room size in meters from 1 to 100, each channel hears them at slightly other times, and the damping from 0 to 1 takes their highs away, as soft walls do. The reflections mix at the wet level over the input at the dry level, and every setting changes at run time.
class EarlyReflections final : public Effect {
  public:
    struct Settings {
        float roomSize = 10.0F;
        float damping = 0.3F;
        float wet = 0.4F;
        float dry = 1.0F;
    };

    static constexpr float kMinRoomSize = 1.0F;
    static constexpr float kMaxRoomSize = 100.0F;

    explicit EarlyReflections(const Settings& settings);

    // Describes the effect to the type registry, with its settings as properties.
    static void describe(core::TypeBuilder<EarlyReflections>& type);

    [[nodiscard]] float getRoomSize() const noexcept {
        return roomSize.load(std::memory_order_relaxed);
    }
    void setRoomSize(float value);
    [[nodiscard]] float getDamping() const noexcept {
        return damping.load(std::memory_order_relaxed);
    }
    void setDamping(float value);
    [[nodiscard]] float getWet() const noexcept {
        return wet.load(std::memory_order_relaxed);
    }
    void setWet(float value);
    [[nodiscard]] float getDry() const noexcept {
        return dry.load(std::memory_order_relaxed);
    }
    void setDry(float value);

    // Returns the time of the last reflection of the room.
    [[nodiscard]] float getTail() const noexcept override;

  private:
    static constexpr std::size_t kTaps = 8;
    static constexpr float kSpeedOfSound = 343.0F;

    // The times of the reflections as shares of the time that sound takes to cross the room twice, and their levels, which fall as the paths grow.
    static constexpr std::array<float, kTaps> kTapTimes{0.13F, 0.21F, 0.34F, 0.42F, 0.55F, 0.68F, 0.81F, 1.0F};
    static constexpr std::array<float, kTaps> kTapLevels{0.62F, 0.5F, 0.43F, 0.36F, 0.3F, 0.25F, 0.21F, 0.17F};

    // How much later each channel after the first hears a reflection, as a share of its time.
    static constexpr float kChannelSpread = 0.07F;
    static constexpr std::uint32_t kWidestLayout = 8;

    static void requireRoomSize(float value);
    static void requireShare(float value, const char* name);

    void prepare(std::uint32_t rate, std::uint32_t count) override;
    void process(const float* input, float* output, std::uint32_t frames) noexcept override;

    std::atomic<float> roomSize;
    std::atomic<float> damping;
    std::atomic<float> wet;
    std::atomic<float> dry;

    // Audio thread state: one interleaved ring of frames and the low-pass state of each channel.
    float sampleRate = 0.0F;
    std::uint32_t channels = 0;
    std::vector<float> ring;
    std::size_t ringFrames = 0;
    std::size_t writeFrame = 0;
    std::vector<float> lowPass;
};

} // namespace haylen::audio
