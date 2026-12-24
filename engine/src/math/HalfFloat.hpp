#pragma once

#include <algorithm>
#include <bit>
#include <cmath>
#include <cstdint>

namespace haylen::math {

// The bits of half floats, which images and vertex data of the GPU hold where a byte is too coarse and a float too large.
class HalfFloat final {
  public:
    // The largest finite half float, the smallest normal one and the steps of the subnormal halves below it.
    static constexpr float kLargest = 65504.0F;
    static constexpr float kSmallestNormal = 6.103515625e-05F;
    static constexpr float kSubnormalSteps = 16777216.0F;
    static constexpr std::uint16_t kFirstNormal = 0x0400U;
    static constexpr std::uint16_t kSign = 0x8000U;

    // The bits of an infinite half float and of one that is not a number.
    static constexpr std::uint16_t kInfinite = 0x7C00U;
    static constexpr std::uint16_t kNotANumber = 0x7E00U;

    HalfFloat() = delete;

    // Converts a finite value to the bits of a half float, rounding to the nearest and keeping its size within the largest finite half.
    // Both sizes are computed without a branch, so a loop over many values converts several at once.
    [[nodiscard]] static std::uint16_t fromFloat(float value) noexcept {
        const std::uint32_t sign = value < 0.0F ? kSign : 0U;
        const float size = std::min(std::abs(value), kLargest);
        const auto bits = std::bit_cast<std::uint32_t>(size);
        const std::uint32_t normal = (bits + 0x0FFFU + ((bits >> 13U) & 1U) - 0x38000000U) >> 13U;

        // The last bit of a float from one half to one is worth one step of the subnormal halves, so the sum counts the steps.
        const std::uint32_t steps = std::bit_cast<std::uint32_t>(size + 0.5F) - std::bit_cast<std::uint32_t>(0.5F);
        return static_cast<std::uint16_t>(sign | (size < kSmallestNormal ? steps : normal));
    }

    // Converts any value to the bits of a half float the way `fromFloat` does, keeping what is infinite infinite and what is not a number not a number.
    [[nodiscard]] static std::uint16_t fromAnyFloat(float value) noexcept;

    // Converts the bits of a finite half float back to its value.
    [[nodiscard]] static float toFloat(std::uint16_t bits) noexcept;
};

} // namespace haylen::math
