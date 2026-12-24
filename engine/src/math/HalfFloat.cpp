#include "math/HalfFloat.hpp"

#include <bit>
#include <cmath>
#include <cstdint>

namespace haylen::math {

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
