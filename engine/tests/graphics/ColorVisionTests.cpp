#include "haylen/graphics/ColorVision.hpp"

#include <gtest/gtest.h>

#include <array>
#include <cstddef>

namespace haylen::graphics {

class ColorVisionTest : public ::testing::Test {
  protected:
    static std::array<float, 3> apply(const ColorVision::Matrix& matrix, std::array<float, 3> color) {
        std::array<float, 3> result{};
        for (std::size_t row = 0; row < 3; ++row) {
            result[row] = matrix[row][0] * color[0] + matrix[row][1] * color[1] + matrix[row][2] * color[2];
        }

        return result;
    }
};

TEST_F(ColorVisionTest, KeepsTheColorsOfNormalVision) {
    for (const bool correct : {false, true}) {
        EXPECT_EQ(apply(ColorVision::getMatrix(ColorVision::Kind::Normal, correct), {0.25F, 0.5F, 0.75F}), (std::array<float, 3>{0.25F, 0.5F, 0.75F}));
    }
}

TEST_F(ColorVisionTest, KeepsTheGraysOfEveryDeficiency) {
    for (const ColorVision::Kind kind : {ColorVision::Kind::Protanopia, ColorVision::Kind::Deuteranopia, ColorVision::Kind::Tritanopia}) {
        for (const bool correct : {false, true}) {
            for (const float channel : apply(ColorVision::getMatrix(kind, correct), {0.5F, 0.5F, 0.5F})) {
                EXPECT_NEAR(channel, 0.5F, 0.001F);
            }
        }
    }
}

// Without green cones, red and green look alike, and the correction moves what the eye loses into blue, so they differ there.
TEST_F(ColorVisionTest, ShowsAndCorrectsWhatAnEyeWithoutGreenConesLoses) {
    const ColorVision::Matrix seen = ColorVision::getMatrix(ColorVision::Kind::Deuteranopia, false);
    const std::array<float, 3> red = apply(seen, {1.0F, 0.0F, 0.0F});
    const std::array<float, 3> green = apply(seen, {0.0F, 1.0F, 0.0F});
    EXPECT_NEAR(red[0] / red[1], green[0] / green[1], 0.15F);

    const ColorVision::Matrix corrected = ColorVision::getMatrix(ColorVision::Kind::Deuteranopia, true);
    EXPECT_GT(apply(corrected, {1.0F, 0.0F, 0.0F})[2] - apply(corrected, {0.0F, 1.0F, 0.0F})[2], 0.5F);
}

} // namespace haylen::graphics
