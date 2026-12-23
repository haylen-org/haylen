#include <gtest/gtest.h>

#include <algorithm>
#include <array>
#include <cstddef>

#include "2d/graphics/BlurDraw2D.hpp"
#include "2d/graphics/BlurPyramid2D.hpp"

namespace haylen::graphics2d {

class BlurPyramid2DTest : public ::testing::Test {
  protected:
    static constexpr float kTolerance = 1.0e-4F;
};

// A blur takes the sizes until one of them blurs over its radius, and an image too small for it takes as many as it holds.
TEST_F(BlurPyramid2DTest, TakesTheSizesThatReachItsRadius) {
    EXPECT_EQ(BlurPyramid2D::getLevelCount(1024, 1024, 0.0F), 0U);
    EXPECT_EQ(BlurPyramid2D::getLevelCount(1024, 1024, 2.0F), 1U);
    for (const float radius : {8.0F, 20.0F, 64.0F, 150.0F}) {
        const std::size_t levels = BlurPyramid2D::getLevelCount(4096, 4096, radius);
        const float deviation = radius * BlurPyramid2D::kDeviation;
        ASSERT_GE(levels, 2U);
        EXPECT_GE(BlurPyramid2D::getVariance(levels - 1), deviation * deviation);
        EXPECT_LT(BlurPyramid2D::getVariance(levels - 2), deviation * deviation);
    }

    EXPECT_EQ(BlurPyramid2D::getLevelCount(16, 16, 1000.0F), 2U);
    EXPECT_EQ(BlurPyramid2D::getLevelCount(1 << 14, 1 << 14, 1.0e6F), BlurPyramid2D::kLevels);
}

// The atlas holds every size apart from the others, whatever the shape of the image.
TEST_F(BlurPyramid2DTest, LaysItsSizesOutWithoutOverlap) {
    for (const std::array<int, 2> image : {std::array{1000, 300}, std::array{300, 1000}, std::array{257, 255}}) {
        const std::size_t levels = BlurPyramid2D::getLevelCount(image[0], image[1], 1000.0F);
        const math::Vec2 atlas = BlurPyramid2D::getAtlasSize(image[0], image[1], levels);
        for (std::size_t level = 0; level < levels; ++level) {
            const math::Rect2D slot = BlurPyramid2D::getSlot(image[0], image[1], level);
            EXPECT_LE(slot.getMax().x, atlas.x);
            EXPECT_LE(slot.getMax().y, atlas.y);
            for (std::size_t other = 0; other < level; ++other) {
                EXPECT_TRUE(slot.intersection(BlurPyramid2D::getSlot(image[0], image[1], other)).isEmpty());
            }
        }
    }
}

// The rows of the parameters take a point of the image to its share of the area, so the middle of an area reads the middle of its map.
TEST_F(BlurPyramid2DTest, PlacesTheAreaOfItsMapOnTheImage) {
    BlurMap2D map;
    map.setStops(std::array{BlurMap2D::Stop{0.0F, 0.0F}, BlurMap2D::Stop{1.0F, 20.0F}});
    const BlurDraw2D draw{.map = map, .radius = 0.0F};
    const math::Rect2D area{50.0F, 20.0F, 100.0F, 60.0F};
    const std::size_t levels = BlurPyramid2D::getLevelCount(200, 100, draw.getLargestRadius());
    const BlurPyramid2D::Box box{.pixels = area, .leavesRest = true};
    const BlurPyramid2D::Params params = BlurPyramid2D::makeParams(draw, BlurPyramid2D::place(area), &box, 200, 100, levels, BlurPyramid2D::getAtlasSize(200, 100, levels));

    const math::Vec2 middle{100.0F / 200.0F, 50.0F / 100.0F};
    EXPECT_NEAR(params.across[0] * middle.x + params.across[1] * middle.y + params.across[2], 0.5F, kTolerance);
    EXPECT_NEAR(params.down[0] * middle.x + params.down[1] * middle.y + params.down[2], 0.5F, kTolerance);
    EXPECT_NEAR(params.across[3], 100.0F, kTolerance);
    EXPECT_NEAR(params.down[3], 60.0F, kTolerance);
    EXPECT_FLOAT_EQ(params.settings[1], 2.0F);
    EXPECT_FLOAT_EQ(params.settings[2], static_cast<float>(levels));
    EXPECT_FLOAT_EQ(params.settings[3], 2.0F);
    EXPECT_NEAR(params.steps[1][1], 20.0F * BlurPyramid2D::kDeviation, kTolerance);
}

} // namespace haylen::graphics2d
