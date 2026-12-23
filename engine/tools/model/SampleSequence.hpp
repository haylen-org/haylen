#pragma once

#include <cstdint>

#include "haylen/math/Vec2.hpp"

namespace haylen::tools::model {

// The numbers from 0 to 1 that one sample of a bake takes in turn, the points of a Sobol sequence that every pair of dimensions shuffles and scrambles on its own. The samples of one seed cover every pair evenly, so a bake settles with far fewer of them than with random numbers, and the numbers depend on the seed and the place of the sample alone, whatever thread draws them.
class SampleSequence final {
  public:
    SampleSequence(std::uint32_t seed, std::uint32_t sample) noexcept : scramble(seed), index(sample) {}

    // The next pair of numbers, each from 0 to just below 1.
    [[nodiscard]] math::Vec2 next() noexcept;

    // A seed for the part of something with a seed of its own, such as a texel of a mesh.
    [[nodiscard]] static std::uint32_t mix(std::uint32_t seed, std::uint32_t part) noexcept;

    // The number from 0 to just below 1 that the bits stand for.
    [[nodiscard]] static float toShare(std::uint32_t bits) noexcept;

  private:
    [[nodiscard]] static std::uint32_t reverse(std::uint32_t bits) noexcept;

    // Swaps the halves of every interval of the binary digits at random, which keeps how evenly the points of a sequence lie.
    [[nodiscard]] static std::uint32_t shuffle(std::uint32_t bits, std::uint32_t seed) noexcept;

    std::uint32_t scramble = 0;
    std::uint32_t index = 0;
    std::uint32_t pair = 0;
};

} // namespace haylen::tools::model
