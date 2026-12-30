#include <gtest/gtest.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>

#include "2d/graphics/BlurKernel2D.hpp"

namespace haylen::graphics2d {

class BlurKernel2DTest : public ::testing::Test {
  protected:
    static constexpr std::array<float, 16> kRow{0.0F, 1.0F, 0.2F, 0.9F, 0.4F, 0.0F, 1.0F, 1.0F, 0.1F, 0.7F, 0.3F, 0.8F, 0.0F, 0.0F, 1.0F, 0.6F};
    static constexpr math::Vec2 kSize{16.0F, 16.0F};

    // Reads the row the way a sampler with linear filtering does, at a way in texels from the middle of the texel, clamped to the ends of the row.
    [[nodiscard]] static float read(std::size_t texel, float way) {
        const float place = static_cast<float>(texel) + way;
        const float below = std::floor(place);
        const auto at = [](float index) { return kRow[static_cast<std::size_t>(std::clamp(index, 0.0F, static_cast<float>(kRow.size() - 1)))]; };
        return std::lerp(at(below), at(below + 1.0F), place - below);
    }

    [[nodiscard]] static float readBoth(std::size_t texel, float way) {
        return read(texel, way) + read(texel, -way);
    }

    // What nine taps so many texels apart make of the texel.
    [[nodiscard]] static float tapNine(std::size_t texel, float spacing) {
        float sum = read(texel, 0.0F) * BlurKernel2D::kTaps[0];
        for (std::size_t tap = 1; tap < BlurKernel2D::kTaps.size(); ++tap) {
            sum += readBoth(texel, static_cast<float>(tap) * spacing) * BlurKernel2D::kTaps[tap];
        }

        return sum;
    }
};

// The reads between the texels give what the nine taps give at every spacing, also at the ends of the image, along either axis.
TEST_F(BlurKernel2DTest, GivesThePixelsOfItsNineTapsWithFewerReads) {
    for (const float spacing : {0.5F, 0.6F, 0.75F, 0.9F, 1.0F}) {
        SCOPED_TRACE(spacing);
        const BlurKernel2D across = BlurKernel2D::make({spacing, 0.0F}, kSize);
        const BlurKernel2D down = BlurKernel2D::make({0.0F, spacing}, kSize);
        EXPECT_EQ(across.reads, spacing > 0.5F ? BlurKernel2D::Reads::Five : BlurKernel2D::Reads::Three);
        EXPECT_EQ(across.weights, down.weights);
        EXPECT_FLOAT_EQ(across.taps[0], down.taps[1]);
        EXPECT_FLOAT_EQ(across.taps[2], down.taps[3]);
        EXPECT_FLOAT_EQ(across.taps[1] + across.taps[3] + down.taps[0] + down.taps[2], 0.0F);
        for (std::size_t texel = 0; texel < kRow.size(); ++texel) {
            const float drawn = read(texel, 0.0F) * across.weights[0] + readBoth(texel, across.taps[0] * kSize.x) * across.weights[1] + readBoth(texel, across.taps[2] * kSize.x) * across.weights[2];
            EXPECT_NEAR(drawn, tapNine(texel, spacing), 1.0e-5F) << "The texel " << texel << ".";
        }
    }
}

// Taps further apart than a texel skip texels that no read between them may mix, so all nine stay.
TEST_F(BlurKernel2DTest, KeepsTheNineTapsOfStepsLongerThanATexel) {
    const BlurKernel2D kernel = BlurKernel2D::make({1.5F, 0.0F}, kSize);
    EXPECT_EQ(kernel.reads, BlurKernel2D::Reads::Nine);
    EXPECT_FLOAT_EQ(kernel.taps[0], 1.5F / 16.0F);
    EXPECT_FLOAT_EQ(kernel.weights[0] + 2.0F * (kernel.weights[1] + kernel.weights[2] + kernel.weights[3] + kernel.taps[2]), 1.0F);
}

} // namespace haylen::graphics2d
