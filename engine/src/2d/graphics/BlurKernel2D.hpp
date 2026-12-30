#pragma once

#include <array>
#include <cstdint>

#include "haylen/math/Vec2.hpp"

namespace haylen::graphics2d {

// The reads of the filter program that blur an image along one axis with nine taps of a Gaussian curve. Taps that lie a texel or less apart mix a few whole texels, so the filter of the sampler reads two neighbors of them at once in the place between them that weighs each one as the taps do, and three or five reads give the pixels of the nine.
struct BlurKernel2D {
    // How many reads the program makes: three where every tap lies within two texels, five within four, and the nine taps themselves for steps longer than a texel, which only an image of a few texels takes.
    enum class Reads : std::uint8_t {
        Three,
        Five,
        Nine,
    };

    using Vector = std::array<float, 4>;

    // The share of the curve that each tap takes, from the middle one out.
    static constexpr std::array<float, 5> kTaps{0.2270270F, 0.1945946F, 0.1216216F, 0.0540540F, 0.0162162F};

    Reads reads = Reads::Nine;

    // The ways to the first and the second read on one side as shares of the image, and the weights of the middle, the first and the second one. The nine taps take their step, the weight of the last one, and the weights of the four before it.
    Vector taps{};
    Vector weights{};

    // Returns the reads for taps that lie `step` texels apart along one axis of an image of the size in texels.
    [[nodiscard]] static BlurKernel2D make(math::Vec2 step, math::Vec2 size) noexcept;
};

} // namespace haylen::graphics2d
