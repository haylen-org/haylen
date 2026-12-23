#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>
#include <vector>

#include "haylen/math/GerstnerWaves3D.hpp"
#include "haylen/math/Vec2.hpp"

namespace haylen::math {

// The sea that a wind raises over open water, by the JONSWAP spectrum of ocean waves, in meters and seconds. It gives the longest waves, which carry almost all of its height, as `GerstnerWaves3D` for the physics and for every renderer, and tells how high the shorter waves are, which only a renderer adds. The same options give the same waves to the bit on every platform.
class WaveSpectrum3D final {
  public:
    struct Options {
        // The direction on the plane `x`, `z` that the wind blows along, its speed in meters per second ten meters above the water, and the meters of open water that it blew over, which a lake has few of.
        Vec2 direction{1.0F, 0.0F};
        float windSpeed = 8.0F;
        float fetch = 100000.0F;

        // The share of the waves from 0 to 1 that runs in every direction, while the rest follows the wind.
        float spread = 0.2F;

        // How sharp the crests turn, where 0 keeps round waves and 1 moves the water as deep water moves.
        float choppiness = 1.0F;

        // The height of the sea in meters from trough to crest, the mean of its highest third, or nothing for the height that the wind raises.
        std::optional<float> height{};
        std::uint64_t seed = 1;
    };

    // The long waves of a sea.
    static constexpr std::size_t kWaves = 16;

    // Throws `std::invalid_argument` with a sentence that says what a sea takes for a direction that is zero or not finite, a speed, a fetch or a height that is not above zero, a spread outside 0 to 1, a choppiness outside 0 to 2 and values that are not finite.
    explicit WaveSpectrum3D(const Options& settings);

    [[nodiscard]] const Options& getOptions() const noexcept {
        return options;
    }

    // The longest waves of the sea.
    [[nodiscard]] const GerstnerWaves3D& getWaves() const noexcept {
        return waves;
    }

    // The height from trough to crest, the mean of the highest third, of the whole sea and of the shorter waves alone, which the long waves leave out.
    [[nodiscard]] float getHeight() const noexcept {
        return height;
    }
    [[nodiscard]] float getDetailHeight() const noexcept {
        return detailHeight;
    }

    // The length in meters of the longest of the shorter waves.
    [[nodiscard]] float getDetailWavelength() const noexcept {
        return detailWavelength;
    }

    // What the spectrum takes besides its options: the frequency of its highest waves in radians per second and its scale, the numerator of its density, so the density at a frequency is the scale over its fifth power times the shape around the peak.
    [[nodiscard]] float getPeakFrequency() const noexcept {
        return peakFrequency;
    }
    [[nodiscard]] float getScale() const noexcept {
        return scale;
    }

  private:
    // The long waves span these multiples of the peak frequency. The waves past the last one hold a thirtieth of the energy of the sea, and those before the first one next to none.
    static constexpr float kFirstFrequency = 0.6F;
    static constexpr float kLastFrequency = 2.5F;

    // How far the height of the sea is summed, past which the waves add nothing that shows, and the steps of each sum.
    static constexpr float kHighestFrequency = 40.0F;
    static constexpr int kSteps = 64;

    static void check(const Options& settings);

    // The density of the energy at a frequency, and the sum of it between two frequencies.
    [[nodiscard]] float getDensity(float frequency) const noexcept;
    [[nodiscard]] float sumEnergy(float from, float to) const noexcept;
    [[nodiscard]] std::vector<GerstnerWaves3D::Wave> makeWaves() const;

    Options options;
    GerstnerWaves3D waves;
    float peakFrequency = 0.0F;
    float scale = 0.0F;
    float height = 0.0F;
    float detailHeight = 0.0F;
    float detailWavelength = 0.0F;
};

} // namespace haylen::math
