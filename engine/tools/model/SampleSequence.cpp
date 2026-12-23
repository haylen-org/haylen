#include "model/SampleSequence.hpp"

namespace haylen::tools::model {

math::Vec2 SampleSequence::next() noexcept {
    const std::uint32_t seed = mix(scramble, pair++);
    const std::uint32_t place = shuffle(index, seed);

    // The first dimension of Sobol mirrors the digits of the place, and the second one adds the directions of the digits that are set.
    std::uint32_t second = 0;
    std::uint32_t direction = 0x80000000U;
    for (std::uint32_t digits = place; digits != 0; digits >>= 1U) {
        if ((digits & 1U) != 0) {
            second ^= direction;
        }

        direction ^= direction >> 1U;
    }

    return {toShare(shuffle(reverse(place), mix(seed, 1))), toShare(shuffle(second, mix(seed, 2)))};
}

std::uint32_t SampleSequence::mix(std::uint32_t seed, std::uint32_t part) noexcept {
    std::uint32_t value = seed ^ (part * 0x9E3779B9U + 0x7F4A7C15U + (seed << 6U) + (seed >> 2U));
    value ^= value >> 16U;
    value *= 0x85EBCA6BU;
    value ^= value >> 13U;
    value *= 0xC2B2AE35U;
    return value ^ (value >> 16U);
}

std::uint32_t SampleSequence::reverse(std::uint32_t bits) noexcept {
    bits = (bits << 16U) | (bits >> 16U);
    bits = ((bits & 0x00FF00FFU) << 8U) | ((bits & 0xFF00FF00U) >> 8U);
    bits = ((bits & 0x0F0F0F0FU) << 4U) | ((bits & 0xF0F0F0F0U) >> 4U);
    bits = ((bits & 0x33333333U) << 2U) | ((bits & 0xCCCCCCCCU) >> 2U);
    return ((bits & 0x55555555U) << 1U) | ((bits & 0xAAAAAAAAU) >> 1U);
}

// Each multiplication by an even number carries a digit only into the ones above it, so on mirrored digits each one turns by the digits before it alone.
std::uint32_t SampleSequence::shuffle(std::uint32_t bits, std::uint32_t seed) noexcept {
    std::uint32_t value = reverse(bits);
    value += seed;
    value ^= value * 0x6C50B47CU;
    value ^= value * 0xB82F1E52U;
    value ^= value * 0xC7AFE638U;
    value ^= value * 0x8D22F6E6U;
    return reverse(value);
}

// The upper 24 bits fit a float exactly, so no share rounds up to 1.
float SampleSequence::toShare(std::uint32_t bits) noexcept {
    return static_cast<float>(bits >> 8U) * 0x1.0p-24F;
}

} // namespace haylen::tools::model
