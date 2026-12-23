#include "math/HalfFloat.hpp"

#include <algorithm>
#include <bit>
#include <cmath>
#include <cstdint>

namespace haylen::math {

// The size of a value takes the bits of its half, and a negative value sets the bit of the sign on top of them.
std::uint16_t HalfFloat::fromFloat(float value) noexcept {
    const std::uint16_t sign = value < 0.0F ? kSign : 0U;
    const float size = std::min(std::abs(value), kLargest);
    if (size < kSmallestNormal) {
        return static_cast<std::uint16_t>(sign | static_cast<std::uint16_t>(std::lround(size * kSubnormalSteps)));
    }

    const auto bits = std::bit_cast<std::uint32_t>(size);
    const std::uint32_t rounded = bits + 0x0FFFU + ((bits >> 13U) & 1U);
    return static_cast<std::uint16_t>(sign | ((rounded - 0x38000000U) >> 13U));
}

std::uint16_t HalfFloat::fromAnyFloat(float value) noexcept {
    if (std::isnan(value)) {
        return kNotANumber;
    }

    if (std::isinf(value)) {
        return value < 0.0F ? static_cast<std::uint16_t>(kInfinite | kSign) : kInfinite;
    }

    return fromFloat(value);
}

// A subnormal half counts steps of the smallest one, and a normal half moves its exponent and fraction into the bits of a float.
float HalfFloat::toFloat(std::uint16_t bits) noexcept {
    const std::uint16_t size = bits & static_cast<std::uint16_t>(~kSign);
    const float magnitude = size < kFirstNormal ? static_cast<float>(size) / kSubnormalSteps : std::bit_cast<float>((static_cast<std::uint32_t>(size) << 13U) + 0x38000000U);
    return (bits & kSign) != 0U ? -magnitude : magnitude;
}

} // namespace haylen::math
