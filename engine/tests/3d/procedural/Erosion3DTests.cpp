#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <numeric>
#include <vector>

#include "haylen/3d/procedural/Erosion3D.hpp"
#include "haylen/math/Math.hpp"
#include "haylen/math/Noise2D.hpp"

namespace haylen::procedural3d {

// Wears ground the way games do and checks that it stays ground.
class Erosion3DTest : public ::testing::Test {
  protected:
    static constexpr Erosion3D::Grid kGrid{.width = 97, .depth = 81, .spacing = 2.0F};

    [[nodiscard]] static std::vector<float> makeHills() {
        const math::Noise2D noise(5);
        std::vector<float> heights;
        for (int z = 0; z < kGrid.depth; ++z) {
            for (int x = 0; x < kGrid.width; ++x) {
                heights.push_back(noise.fractal(static_cast<float>(x) * 0.02F, static_cast<float>(z) * 0.02F, 5, 2.0F, 0.5F) * 35.0F);
            }
        }

        return heights;
    }
};

// Heavy rain fills the hollows with a part of what it takes from the slopes and carries the rest out of the grid. No amount of it digs pits below the lowest valley.
TEST_F(Erosion3DTest, RainMovesGroundFromTheSlopesIntoTheHollows) {
    const std::vector<float> before = makeHills();
    std::vector<float> after = before;
    const Erosion3D::Marks marks = Erosion3D::erode(after, kGrid, {.rain = Erosion3D::Rain{.seed = 3, .drops = 60000}});
    EXPECT_GE(*std::ranges::min_element(after), *std::ranges::min_element(before));
    EXPECT_LE(*std::ranges::max_element(after), *std::ranges::max_element(before));

    const float worn = std::accumulate(marks.worn.begin(), marks.worn.end(), 0.0F);
    const float settled = std::accumulate(marks.settled.begin(), marks.settled.end(), 0.0F);
    EXPECT_GT(settled, worn * 0.1F);
    EXPECT_LE(settled, worn);
    const float lost = std::accumulate(before.begin(), before.end(), 0.0F) - std::accumulate(after.begin(), after.end(), 0.0F);
    EXPECT_NEAR(lost, worn - settled, worn * 0.01F);
    EXPECT_EQ(after.front(), before.front());
}

TEST_F(Erosion3DTest, SlidesTurnACliffIntoASlopeOfRest) {
    std::vector<float> heights(static_cast<std::size_t>(kGrid.width) * static_cast<std::size_t>(kGrid.depth));
    for (std::size_t sample = 0; sample < heights.size(); ++sample) {
        heights[sample] = sample % static_cast<std::size_t>(kGrid.width) < 48 ? 20.0F : 0.0F;
    }
    static_cast<void>(Erosion3D::erode(heights, kGrid, {.slides = Erosion3D::Slides{.passes = 2000, .restAngle = math::Math::kPi / 4.0F}}));
    float steepest = 0.0F;
    for (std::size_t x = 1; x < static_cast<std::size_t>(kGrid.width); ++x) {
        steepest = std::max(steepest, std::fabs(heights[x] - heights[x - 1]) / kGrid.spacing);
    }
    EXPECT_NEAR(steepest, 1.0F, 0.02F);
    EXPECT_FLOAT_EQ(heights.front(), 20.0F);
}

} // namespace haylen::procedural3d
