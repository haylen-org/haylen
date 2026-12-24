#include <gtest/gtest.h>

#include <cmath>
#include <cstdint>
#include <string>
#include <vector>

#include "2d/graphics/VectorAtlas2D.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/graphics/VectorFormats.hpp"
#include "haylen/graphics/VectorImage.hpp"
#include "support/LuaFixture.hpp"
#include "support/TestFiles.hpp"

namespace haylen::lua::graphics2d {

class VectorAtlas2DTest : public ::testing::Test {
  protected:
    static constexpr const char* kSquare = R"(<svg xmlns="http://www.w3.org/2000/svg" width="10" height="10"><rect width="10" height="10" fill="#FF8000"/></svg>)";

    [[nodiscard]] static haylen::graphics::VectorImage square() {
        return haylen::graphics::VectorFormats().open(test::TestFiles::bytes(kSquare));
    }

    test::LuaFixture fixture;
};

TEST_F(VectorAtlas2DTest, RoundsScalesUpToQuarterOctaveSteps) {
    EXPECT_EQ(haylen::graphics2d::VectorAtlas2D::stepOf(1.0F), 0);
    EXPECT_EQ(haylen::graphics2d::VectorAtlas2D::stepOf(1.1F), 1);
    EXPECT_EQ(haylen::graphics2d::VectorAtlas2D::stepOf(2.0F), 4);
    EXPECT_EQ(haylen::graphics2d::VectorAtlas2D::stepOf(0.5F), -4);
    EXPECT_FLOAT_EQ(haylen::graphics2d::VectorAtlas2D::scaleOf(4), 2.0F);
    EXPECT_GE(haylen::graphics2d::VectorAtlas2D::scaleOf(haylen::graphics2d::VectorAtlas2D::stepOf(1.37F)), 1.37F);
}

// The first raster of an image is there at once, a new scale draws the nearest raster until its own arrives from the task pool, and rasters of every image share a page.
TEST_F(VectorAtlas2DTest, MakesTheFirstRasterAtOnceAndTheOthersInTheBackground) {
    haylen::graphics2d::VectorAtlas2D atlas(fixture.engine().getGraphics(), fixture.engine().getJobs());
    const haylen::graphics::VectorImage image = square();
    const haylen::graphics2d::VectorAtlas2D::Raster first = atlas.find(image, 1.0F, 1);
    ASSERT_TRUE(first.texture.isValid());
    EXPECT_EQ(first.source.getSize(), haylen::math::Vec2(10.0F, 10.0F));
    EXPECT_EQ(atlas.find(image, 1.0F, 1).source, first.source);

    const haylen::graphics2d::VectorAtlas2D::Raster waiting = atlas.find(image, 2.0F, 2);
    EXPECT_EQ(waiting.source, first.source);
    ASSERT_TRUE(fixture.frameUntil([&] { return atlas.find(image, 2.0F, 3).source.width == 20.0F; }));
    EXPECT_EQ(atlas.find(image, 2.0F, 4).texture, first.texture);

    const haylen::graphics2d::VectorAtlas2D::Raster other = atlas.find(square(), 1.0F, 5);
    EXPECT_EQ(other.texture, first.texture);
    EXPECT_NE(other.source, first.source);
    EXPECT_EQ(atlas.getPageCount(), 1U);
}

// Once the atlas holds as many pages as it may, the page that drew longest ago starts over with a new texture, while the pages drawn in the frame stay.
TEST_F(VectorAtlas2DTest, StartsTheLeastRecentPageOverWhenFull) {
    haylen::graphics2d::VectorAtlas2D atlas(fixture.engine().getGraphics(), fixture.engine().getJobs());
    const float large = static_cast<float>(haylen::graphics2d::VectorAtlas2D::kPageSize) * 0.06F;
    std::vector<haylen::graphics::VectorImage> images;
    std::vector<haylen::graphics2d::VectorAtlas2D::Raster> rasters;
    for (std::size_t index = 0; index < haylen::graphics2d::VectorAtlas2D::kMaxPages; ++index) {
        images.push_back(square());
        rasters.push_back(atlas.find(images.back(), large, index + 1));
    }

    EXPECT_EQ(atlas.getPageCount(), haylen::graphics2d::VectorAtlas2D::kMaxPages);

    images.push_back(square());
    const haylen::graphics2d::VectorAtlas2D::Raster newest = atlas.find(images.back(), large, haylen::graphics2d::VectorAtlas2D::kMaxPages + 1);
    EXPECT_EQ(atlas.getPageCount(), haylen::graphics2d::VectorAtlas2D::kMaxPages);
    EXPECT_NE(newest.texture, rasters.front().texture);
    EXPECT_EQ(atlas.find(images[1], large, haylen::graphics2d::VectorAtlas2D::kMaxPages + 1).texture, rasters[1].texture);

    // The image whose page started over makes its raster again.
    EXPECT_NE(atlas.find(images.front(), large, haylen::graphics2d::VectorAtlas2D::kMaxPages + 2).texture, rasters.front().texture);
}

// A raster that arrives from the task pool after its image left the atlas and came back with the same step keeps the place it already has, so the pages that start over later forget each raster once.
TEST_F(VectorAtlas2DTest, KeepsOnePlaceForARasterThatCameBackWhileItWasMade) {
    haylen::graphics2d::VectorAtlas2D atlas(fixture.engine().getGraphics(), fixture.engine().getJobs());
    const float large = static_cast<float>(haylen::graphics2d::VectorAtlas2D::kPageSize) * 0.06F;
    const float larger = large * 1.5F;
    const haylen::graphics::VectorImage image = square();
    std::vector<haylen::graphics::VectorImage> others;
    std::uint64_t frame = 1;
    // clang-format off
    const auto fillPages = [&] {
        for (std::size_t index = 0; index < haylen::graphics2d::VectorAtlas2D::kMaxPages; ++index) {
            others.push_back(square());
            static_cast<void>(atlas.find(others.back(), large, ++frame));
        }
    };
    // clang-format on

    static_cast<void>(atlas.find(image, large, frame));
    static_cast<void>(atlas.find(image, larger, frame));
    fillPages();
    EXPECT_EQ(atlas.find(image, larger, ++frame).source.width, std::ceil(10.0F * haylen::graphics2d::VectorAtlas2D::scaleOf(haylen::graphics2d::VectorAtlas2D::stepOf(larger))));
    ASSERT_TRUE(fixture.frameUntil([&atlas] { return atlas.getPendingCount() == 0; }));

    fillPages();
    fillPages();
    EXPECT_TRUE(atlas.find(image, larger, ++frame).texture.isValid());
}

// An image drawn far larger than the largest page draws the largest raster that fits in one, so no page outgrows the bound, whatever the device holds.
TEST_F(VectorAtlas2DTest, BoundsThePagesOfImagesDrawnHuge) {
    haylen::graphics2d::VectorAtlas2D atlas(fixture.engine().getGraphics(), fixture.engine().getJobs());
    ASSERT_GT(fixture.engine().getGraphics().getMaxTextureSize(), haylen::graphics2d::VectorAtlas2D::kMaxPageSize);
    const haylen::graphics::VectorImage image = square();
    const haylen::graphics2d::VectorAtlas2D::Raster huge = atlas.find(image, 4000.0F, 1);
    EXPECT_LE(huge.texture.getSize().x, static_cast<float>(haylen::graphics2d::VectorAtlas2D::kMaxPageSize));
    EXPECT_LE(huge.texture.getSize().y, static_cast<float>(haylen::graphics2d::VectorAtlas2D::kMaxPageSize));
    EXPECT_LE(huge.source.width, static_cast<float>(haylen::graphics2d::VectorAtlas2D::kMaxPageSize - 2));
    EXPECT_GT(huge.source.width, static_cast<float>(haylen::graphics2d::VectorAtlas2D::kMaxPageSize) / 2.0F);
    EXPECT_EQ(atlas.find(image, 400000.0F, 2).source, huge.source);
    EXPECT_EQ(atlas.getPendingCount(), 0U);
}

TEST_F(VectorAtlas2DTest, DrawsVectorImagesFromLua) {
    // clang-format off
    fixture.runLua(R"(
        graphics = require('haylen.graphics') graphics2d = require('haylen.graphics2d') scene = require('haylen.scene')
        icon = graphics.newVectorImage('<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 16 16"><circle cx="8" cy="8" r="8" fill="currentColor"/></svg>')
        scene.push({render = function()
            graphics2d.beginScreen()
            for index = 1, 20 do
                graphics2d.drawVector(icon, index * 30, 100, {width = 8 + index * 4, height = 8 + index * 4, color = '#FF40C0FF', rotation = index * 0.1, layer = 1})
            end
            graphics2d.drawVector(icon, 10, 10)
        end})
    )");
    // clang-format on
    fixture.frames(3);
    EXPECT_EQ(fixture.engine().getError(), nullptr);
    EXPECT_EQ(fixture.lua("local stats = graphics2d.stats() return stats.sprites .. ' ' .. stats.drawCalls"), "21 1");

    EXPECT_NE(fixture.lua("graphics2d.beginScreen() graphics2d.drawVector(icon, 0, 0, {source = {0, 0, 4, 4}})").find("Unknown option \"source\""), std::string::npos);
}

} // namespace haylen::lua::graphics2d
