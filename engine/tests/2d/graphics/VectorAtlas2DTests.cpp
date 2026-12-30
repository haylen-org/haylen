#include <gtest/gtest.h>

#include <atomic>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <span>
#include <stdexcept>
#include <string_view>
#include <vector>

#include "2d/graphics/VectorAtlas2D.hpp"
#include "gpu/NullDevice.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/Log.hpp"
#include "haylen/graphics/Image.hpp"
#include "haylen/graphics/VectorFormats.hpp"
#include "haylen/graphics/VectorImage.hpp"
#include "haylen/graphics/VectorPicture.hpp"
#include "support/EngineFixture.hpp"
#include "support/LogListener.hpp"

namespace haylen::graphics2d {

class VectorAtlas2DTest : public ::testing::Test {
  protected:
    [[nodiscard]] static graphics::VectorImage parse(std::string_view svg) {
        return graphics::VectorFormats().open(std::span(reinterpret_cast<const std::uint8_t*>(svg.data()), svg.size()));
    }

    // A square of ten units.
    [[nodiscard]] static graphics::VectorImage makeSquare() {
        return parse(R"(<svg xmlns="http://www.w3.org/2000/svg" width="10" height="10"><rect width="10" height="10" fill="#FF8000"/></svg>)");
    }

    // A white square of ten units whose rasters larger than its size fail while a flag says so, as when no memory is left.
    class ShortPicture final : public graphics::VectorPicture {
      public:
        explicit ShortPicture(const std::atomic<bool>& refusing) : refuses(refusing) {}

        [[nodiscard]] math::Vec2 getSize() const noexcept override {
            return {10.0F, 10.0F};
        }
        [[nodiscard]] graphics::Image rasterize(float scale) const override {
            if (scale > 1.0F && refuses.load()) {
                throw std::runtime_error("No memory is left for the raster.");
            }

            const int side = static_cast<int>(std::ceil(10.0F * scale));
            return graphics::Image(side, side, math::Color::white());
        }
        [[nodiscard]] std::vector<graphics::VectorImage::Area> getAreas(float) const override {
            return {};
        }

      private:
        const std::atomic<bool>& refuses;
    };

    test::EngineFixture fixture;
};

// A page sends the GPU only the region of the rasters it placed since the last upload, so a new image costs its own pixels, never the whole page.
TEST_F(VectorAtlas2DTest, UploadsOnlyTheRegionOfTheRastersAPageTook) {
    fixture.frames(1);
    VectorAtlas2D atlas(fixture.engine().getGraphics(), fixture.engine().getJobs());
    const graphics::VectorImage first = parse(R"(<svg xmlns="http://www.w3.org/2000/svg" width="10" height="10"><rect width="10" height="10" fill="red"/></svg>)");
    static_cast<void>(atlas.find(first, 1.0F, 1));
    atlas.stage(1);
    fixture.frames(1);
    const std::size_t pageBytes = std::size_t{VectorAtlas2D::kPageSize} * VectorAtlas2D::kPageSize * 4U;
    EXPECT_EQ(fixture.device().getGpu().getLastFrame().imageWriteBytes, pageBytes);

    const graphics::VectorImage second = parse(R"(<svg xmlns="http://www.w3.org/2000/svg" width="20" height="12"><rect width="20" height="12" fill="blue"/></svg>)");
    const VectorAtlas2D::Raster raster = atlas.find(second, 1.0F, 2);
    atlas.stage(1);
    fixture.frames(1);
    const auto rasterBytes = static_cast<std::size_t>(raster.source.width * raster.source.height) * 4U;
    EXPECT_EQ(fixture.device().getGpu().getLastFrame().imageWrites, 1);
    EXPECT_EQ(fixture.device().getGpu().getLastFrame().imageWriteBytes, rasterBytes);
    EXPECT_LT(rasterBytes, pageBytes);
}

TEST_F(VectorAtlas2DTest, RoundsScalesUpToQuarterOctaveSteps) {
    EXPECT_EQ(VectorAtlas2D::stepOf(1.0F), 0);
    EXPECT_EQ(VectorAtlas2D::stepOf(1.1F), 1);
    EXPECT_EQ(VectorAtlas2D::stepOf(2.0F), 4);
    EXPECT_EQ(VectorAtlas2D::stepOf(0.5F), -4);
    EXPECT_FLOAT_EQ(VectorAtlas2D::scaleOf(4), 2.0F);
    EXPECT_GE(VectorAtlas2D::scaleOf(VectorAtlas2D::stepOf(1.37F)), 1.37F);
}

// The first raster of an image is there at once, a new scale draws the nearest raster until its own arrives from the task pool, and rasters of every image share a page.
TEST_F(VectorAtlas2DTest, MakesTheFirstRasterAtOnceAndTheOthersInTheBackground) {
    VectorAtlas2D atlas(fixture.engine().getGraphics(), fixture.engine().getJobs());
    const graphics::VectorImage image = makeSquare();
    const VectorAtlas2D::Raster first = atlas.find(image, 1.0F, 1);
    ASSERT_TRUE(first.texture.isValid());
    EXPECT_EQ(first.source.getSize(), math::Vec2(10.0F, 10.0F));
    EXPECT_EQ(atlas.find(image, 1.0F, 1).source, first.source);

    const VectorAtlas2D::Raster waiting = atlas.find(image, 2.0F, 2);
    EXPECT_EQ(waiting.source, first.source);
    ASSERT_TRUE(fixture.frameUntil([&] { return atlas.find(image, 2.0F, 3).source.width == 20.0F; }));
    EXPECT_EQ(atlas.find(image, 2.0F, 4).texture, first.texture);

    const VectorAtlas2D::Raster other = atlas.find(makeSquare(), 1.0F, 5);
    EXPECT_EQ(other.texture, first.texture);
    EXPECT_NE(other.source, first.source);
    EXPECT_EQ(atlas.getPageCount(), 1U);
}

// Once the atlas holds as many pages as it may, the page that drew longest ago starts over with a new texture, while the pages drawn in the frame stay.
TEST_F(VectorAtlas2DTest, StartsTheLeastRecentPageOverWhenFull) {
    VectorAtlas2D atlas(fixture.engine().getGraphics(), fixture.engine().getJobs());
    const float large = static_cast<float>(VectorAtlas2D::kPageSize) * 0.06F;
    std::vector<graphics::VectorImage> images;
    std::vector<VectorAtlas2D::Raster> rasters;
    for (std::size_t index = 0; index < VectorAtlas2D::kMaxPages; ++index) {
        images.push_back(makeSquare());
        rasters.push_back(atlas.find(images.back(), large, index + 1));
    }

    EXPECT_EQ(atlas.getPageCount(), VectorAtlas2D::kMaxPages);

    images.push_back(makeSquare());
    const VectorAtlas2D::Raster newest = atlas.find(images.back(), large, VectorAtlas2D::kMaxPages + 1);
    EXPECT_EQ(atlas.getPageCount(), VectorAtlas2D::kMaxPages);
    EXPECT_NE(newest.texture, rasters.front().texture);
    EXPECT_EQ(atlas.find(images[1], large, VectorAtlas2D::kMaxPages + 1).texture, rasters[1].texture);

    // The image whose page started over makes its raster again.
    EXPECT_NE(atlas.find(images.front(), large, VectorAtlas2D::kMaxPages + 2).texture, rasters.front().texture);
}

// A raster that arrives from the task pool after its image left the atlas and came back with the same step keeps the place it already has, so the pages that start over later forget each raster once.
TEST_F(VectorAtlas2DTest, KeepsOnePlaceForARasterThatCameBackWhileItWasMade) {
    VectorAtlas2D atlas(fixture.engine().getGraphics(), fixture.engine().getJobs());
    const float large = static_cast<float>(VectorAtlas2D::kPageSize) * 0.06F;
    const float larger = large * 1.5F;
    const graphics::VectorImage image = makeSquare();
    std::vector<graphics::VectorImage> others;
    std::uint64_t frame = 1;
    // clang-format off
    const auto fillPages = [&] {
        for (std::size_t index = 0; index < VectorAtlas2D::kMaxPages; ++index) {
            others.push_back(makeSquare());
            static_cast<void>(atlas.find(others.back(), large, ++frame));
        }
    };
    // clang-format on

    static_cast<void>(atlas.find(image, large, frame));
    static_cast<void>(atlas.find(image, larger, frame));
    fillPages();
    EXPECT_EQ(atlas.find(image, larger, ++frame).source.width, std::ceil(10.0F * VectorAtlas2D::scaleOf(VectorAtlas2D::stepOf(larger))));
    ASSERT_TRUE(fixture.frameUntil([&atlas] { return atlas.getPendingCount() == 0; }));

    fillPages();
    fillPages();
    EXPECT_TRUE(atlas.find(image, larger, ++frame).texture.isValid());
}

// A raster that fails stops nothing: the image draws the size that the atlas holds, and a draw asks for the raster again after a pause, which doubles when it fails again, while the log names it once.
TEST_F(VectorAtlas2DTest, AsksAgainForARasterThatFailed) {
    std::atomic<bool> refusing = true;
    const graphics::VectorImage image(std::make_unique<ShortPicture>(refusing));
    VectorAtlas2D atlas(fixture.engine().getGraphics(), fixture.engine().getJobs());
    static_cast<void>(atlas.find(image, 1.0F, 1));
    EXPECT_EQ(atlas.find(image, 2.0F, 2).source.width, 10.0F);
    int failures = 0;
    // clang-format off
    test::LogListener listener([&failures](core::Log::Level level, std::string_view line) {
        failures += level == core::Log::Level::Warning && line.find("No memory is left for the raster.") != std::string_view::npos ? 1 : 0;
    });
    // clang-format on
    ASSERT_TRUE(fixture.frameUntil([&failures] { return failures == 1; }));
    EXPECT_EQ(fixture.engine().getError(), nullptr);

    EXPECT_EQ(atlas.find(image, 2.0F, 3).source.width, 10.0F);
    EXPECT_EQ(atlas.getPendingCount(), 0U) << "The pause has not passed yet.";

    const std::uint64_t second = VectorAtlas2D::kIdleFrames + 5;
    static_cast<void>(atlas.find(image, 2.0F, second));
    EXPECT_EQ(atlas.getPendingCount(), 1U);
    ASSERT_TRUE(fixture.frameUntil([&atlas] { return atlas.getPendingCount() == 0; }));
    EXPECT_EQ(failures, 1);

    refusing = false;
    static_cast<void>(atlas.find(image, 2.0F, second + VectorAtlas2D::kIdleFrames + 1));
    EXPECT_EQ(atlas.getPendingCount(), 0U) << "The pause doubled.";
    const std::uint64_t later = second + 2 * VectorAtlas2D::kIdleFrames;
    EXPECT_TRUE(fixture.frameUntil([&] { return atlas.find(image, 2.0F, later).source.width == 20.0F; }));
}

// A divider as wide as the screen takes a page of its own size and not a square as wide as itself, and the page goes once no frame drew it for ten seconds.
TEST_F(VectorAtlas2DTest, GivesAWideImageAPageOfItsSizeUntilNothingDrawsIt) {
    VectorAtlas2D atlas(fixture.engine().getGraphics(), fixture.engine().getJobs());
    const graphics::VectorImage divider = parse(R"(<svg xmlns="http://www.w3.org/2000/svg" width="3600" height="60"><rect width="3600" height="60" fill="#FF8000"/></svg>)");
    const graphics::VectorImage icon = makeSquare();
    const VectorAtlas2D::Raster wide = atlas.find(divider, 1.0F, 1);
    EXPECT_EQ(wide.texture.getSize(), math::Vec2(3602.0F, 62.0F));
    EXPECT_EQ(wide.source, math::Rect2D(1.0F, 1.0F, 3600.0F, 60.0F));
    static_cast<void>(atlas.find(icon, 4.0F, 1));
    atlas.stage(1);
    EXPECT_EQ(atlas.getPageCount(), 2U);

    static_cast<void>(atlas.find(icon, 4.0F, VectorAtlas2D::kIdleFrames + 2));
    atlas.stage(VectorAtlas2D::kIdleFrames + 2);
    EXPECT_EQ(atlas.getPageCount(), 1U);

    // A device short of memory lets go of the icon too once no frame draws it.
    atlas.releaseUnshown(VectorAtlas2D::kIdleFrames + 3);
    EXPECT_EQ(atlas.getPageCount(), 1U);
    atlas.releaseUnshown(VectorAtlas2D::kIdleFrames + 4);
    EXPECT_EQ(atlas.getPageCount(), 0U);
    EXPECT_TRUE(atlas.find(icon, 4.0F, VectorAtlas2D::kIdleFrames + 4).texture.isValid());

    // The divider that shows again makes its raster again, in the place that its page left.
    EXPECT_EQ(atlas.find(divider, 1.0F, VectorAtlas2D::kIdleFrames + 3).texture.getSize(), wide.texture.getSize());
    EXPECT_EQ(atlas.getPageCount(), 2U);
}

// An image drawn far larger than the largest page draws the largest raster that fits in one, so no page outgrows the bound, whatever the device holds.
TEST_F(VectorAtlas2DTest, BoundsThePagesOfImagesDrawnHuge) {
    VectorAtlas2D atlas(fixture.engine().getGraphics(), fixture.engine().getJobs());
    ASSERT_GT(fixture.engine().getGraphics().getMaxTextureSize(), VectorAtlas2D::kMaxPageSize);
    const graphics::VectorImage image = makeSquare();
    const VectorAtlas2D::Raster huge = atlas.find(image, 4000.0F, 1);
    EXPECT_LE(huge.texture.getSize().x, static_cast<float>(VectorAtlas2D::kMaxPageSize));
    EXPECT_LE(huge.texture.getSize().y, static_cast<float>(VectorAtlas2D::kMaxPageSize));
    EXPECT_LE(huge.source.width, static_cast<float>(VectorAtlas2D::kMaxPageSize - 2));
    EXPECT_GT(huge.source.width, static_cast<float>(VectorAtlas2D::kMaxPageSize) / 2.0F);
    EXPECT_EQ(atlas.find(image, 400000.0F, 2).source, huge.source);
    EXPECT_EQ(atlas.getPendingCount(), 0U);
}

} // namespace haylen::graphics2d
