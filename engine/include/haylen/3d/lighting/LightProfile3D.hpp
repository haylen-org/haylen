#pragma once

#include <cstddef>
#include <memory>
#include <span>
#include <string_view>
#include <vector>

#include "haylen/core/TypeBuilder.hpp"

namespace haylen::lighting3d {

// The distribution of the light of a point light from the photometric data of an IES file of LM-63: the share of its peak intensity that it sends along each direction, on a grid of the vertical angle from its direction, along which it shines, and of the horizontal angle around its direction from its width axis toward the cross product of its direction and its width axis. A profile is a value whose copies share their grid, so every light and world that holds one holds the same profile.
class LightProfile3D final {
  public:
    // The grid of every profile: `kVerticalSamples` vertical angles from 0 to pi, and `kHorizontalSamples` horizontal angles around a whole turn from 0, which wraps, with the horizontal angles of one vertical angle side by side.
    static constexpr std::size_t kVerticalSamples = 64;
    static constexpr std::size_t kHorizontalSamples = 16;
    static constexpr std::size_t kSampleCount = kVerticalSamples * kHorizontalSamples;

    // The most vertical and horizontal angles that a file holds, and the most candela values, which no profile of a real luminaire reaches.
    static constexpr std::size_t kMaxAngles = 4096;
    static constexpr std::size_t kMaxValues = std::size_t{1} << 20;

    // Reads the text of an IES file of LM-63-1995, LM-63-2002 or LM-63-2019 with the photometry of type B or C, whose name the errors give. The intensity of each direction is its candela value times the candela multiplier and the ballast factors of the file. Throws `std::invalid_argument` with a sentence that names the file for a text that is no such file, the photometry of type A, more angles or values than `kMaxAngles` and `kMaxValues`, angles that do not grow or leave the range of their photometry, horizontal angles of type C that cover no range of LM-63, and candela values or factors that are not finite or below 0, or that leave every direction dark.
    [[nodiscard]] static LightProfile3D fromIes(std::string_view text, std::string_view file);

    // Makes a profile of the shares of its peak intensity along the grid, such as those of `getSamples` or of a tool of its own, and of that peak in candela. Throws `std::invalid_argument` for another count than `kSampleCount`, a share outside 0 to 1, shares that leave every direction dark and a peak that is not a finite number above 0.
    [[nodiscard]] static LightProfile3D fromSamples(float peakIntensity, std::vector<float> samples);

    static void describe(core::TypeBuilder<LightProfile3D>& type);

    // The intensity of the brightest direction in candela, which every sample divides.
    [[nodiscard]] float getPeakIntensity() const noexcept;

    // The share of the peak intensity of each direction of the grid.
    [[nodiscard]] std::span<const float> getSamples() const noexcept;

    // The sum of the shares of the peak intensity over every direction, in steradians, which gives the lumens of a light with the profile from its peak intensity in candela.
    [[nodiscard]] float getSolidAngle() const noexcept;

    // The share of the peak intensity that the profile sends along a vertical and a horizontal angle in radians, blended between the four nearest samples of the grid as the renderer blends them.
    [[nodiscard]] float sample(float vertical, float horizontal) const noexcept;

    [[nodiscard]] bool operator==(const LightProfile3D& other) const noexcept {
        return state == other.state;
    }

  private:
    struct State {
        float peakIntensity = 0.0F;
        float solidAngle = 0.0F;
        std::vector<float> samples;
    };

    // The integral of the grid as the renderer blends it: each band of directions between two vertical angles takes the mean of its two rows over the solid angle of the band.
    [[nodiscard]] static float findSolidAngle(std::span<const float> samples) noexcept;

    explicit LightProfile3D(std::shared_ptr<const State> value) noexcept;

    std::shared_ptr<const State> state;
};

} // namespace haylen::lighting3d
