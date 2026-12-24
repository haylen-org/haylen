#include <gtest/gtest.h>

#include <cmath>
#include <cstddef>
#include <numbers>
#include <optional>
#include <span>
#include <stdexcept>

#include "haylen/graphics/Image.hpp"
#include "haylen/graphics/ImageOutline.hpp"
#include "haylen/math/Color.hpp"
#include "haylen/math/Vec2.hpp"

namespace haylen::graphics {

class ImageOutlineTest : public ::testing::Test {
  protected:
    // A disc of the radius in the middle of a square image, transparent around it.
    [[nodiscard]] static Image makeDisc(int side, float radius) {
        Image image(side, side);
        const float middle = static_cast<float>(side) * 0.5F;
        for (int y = 0; y < side; ++y) {
            for (int x = 0; x < side; ++x) {
                const math::Vec2 offset{static_cast<float>(x) + 0.5F - middle, static_cast<float>(y) + 0.5F - middle};
                if (offset.getLength() <= radius) {
                    image.fill({x, y, 1, 1}, math::Color::white());
                }
            }
        }

        return image;
    }

    // Whether the point lies inside the convex polygon or on its edge, whatever the order of its corners.
    [[nodiscard]] static bool contains(std::span<const math::Vec2> polygon, math::Vec2 point) {
        bool left = false;
        bool right = false;
        for (std::size_t index = 0; index < polygon.size(); ++index) {
            const math::Vec2 from = polygon[index];
            const math::Vec2 to = polygon[(index + 1) % polygon.size()];
            const float side = (to.x - from.x) * (point.y - from.y) - (to.y - from.y) * (point.x - from.x);
            left = left || side > 1e-4F;
            right = right || side < -1e-4F;
        }

        return !(left && right);
    }
};

TEST_F(ImageOutlineTest, HoldsEveryVisiblePixelWithATexelOfRoomInAFewCorners) {
    const Image disc = makeDisc(64, 24.0F);
    const std::optional<ImageOutline> outline = ImageOutline::trace(disc, disc.getArea(), 8);
    ASSERT_TRUE(outline.has_value());
    const std::span<const math::Vec2> corners = outline->getCorners();
    EXPECT_GE(corners.size(), ImageOutline::kMinCorners);
    EXPECT_LE(corners.size(), 8U);

    // The filter blends a pixel into the texels around it, so the corners of those texels lie inside too.
    for (int y = 0; y < 64; ++y) {
        for (int x = 0; x < 64; ++x) {
            if (disc.getPixel(x, y).a == 0.0F) {
                continue;
            }

            for (const math::Vec2 corner : {math::Vec2{-1.0F, -1.0F}, math::Vec2{2.0F, -1.0F}, math::Vec2{-1.0F, 2.0F}, math::Vec2{2.0F, 2.0F}}) {
                const math::Vec2 point = (math::Vec2{static_cast<float>(x), static_cast<float>(y)} + corner) / 64.0F;
                EXPECT_TRUE(contains(corners, point)) << x << " " << y;
            }
        }
    }

    // An octagon around the disc covers a little more than the disc and leaves out almost half of the square.
    EXPECT_GT(outline->getCoverage(), std::numbers::pi_v<float> * 24.0F * 24.0F / (64.0F * 64.0F));
    EXPECT_LT(outline->getCoverage(), 0.55F);

    // Fewer corners cover more.
    const std::optional<ImageOutline> square = ImageOutline::trace(disc, disc.getArea(), 4);
    ASSERT_TRUE(square.has_value());
    EXPECT_LE(square->getCorners().size(), 4U);
    EXPECT_GT(square->getCoverage(), outline->getCoverage());
}

// Each smaller mipmap spreads a visible pixel over twice the room, so an outline that kept its first polygon would cut the soft edge of a sprite drawn small.
TEST_F(ImageOutlineTest, GivesEachMipmapTheRoomThatItsPixelsSpreadOver) {
    const Image disc = makeDisc(64, 16.0F);
    const std::optional<ImageOutline> outline = ImageOutline::trace(disc, disc.getArea(), 8);
    ASSERT_TRUE(outline.has_value());
    ASSERT_EQ(outline->getLevelCount(), 3U);
    EXPECT_TRUE(outline->getCorners(3).empty());

    for (std::size_t level = 0; level < outline->getLevelCount(); ++level) {
        // A pixel lies in one texel of the level, whose lookups reach one more texel from its middle.
        const float reach = std::ldexp(1.5F, static_cast<int>(level)) - 1.0F;
        for (int y = 0; y < 64; ++y) {
            for (int x = 0; x < 64; ++x) {
                if (disc.getPixel(x, y).a == 0.0F) {
                    continue;
                }

                for (const math::Vec2 corner : {math::Vec2{-reach, -reach}, math::Vec2{1.0F + reach, -reach}, math::Vec2{-reach, 1.0F + reach}, math::Vec2{1.0F + reach, 1.0F + reach}}) {
                    const math::Vec2 point = (math::Vec2{static_cast<float>(x), static_cast<float>(y)} + corner) / 64.0F;
                    EXPECT_TRUE(contains(outline->getCorners(level), point)) << level << " " << x << " " << y;
                }
            }
        }
    }
}

TEST_F(ImageOutlineTest, TracesOnlyTheAreaItIsGiven) {
    Image sheet(64, 32);
    sheet.fill({0, 0, 32, 32}, math::Color::white());
    const Image disc = makeDisc(32, 12.0F);
    sheet.blit(disc, disc.getArea(), 32, 0);

    const std::optional<ImageOutline> outline = ImageOutline::trace(sheet, {32, 0, 32, 32}, 8);
    ASSERT_TRUE(outline.has_value());
    for (const math::Vec2 corner : outline->getCorners()) {
        EXPECT_GE(corner.x, 0.0F);
        EXPECT_LE(corner.x, 1.0F);
        EXPECT_GE(corner.y, 0.0F);
        EXPECT_LE(corner.y, 1.0F);
    }

    EXPECT_LT(outline->getCoverage(), ImageOutline::kMaxCoverage);
}

TEST_F(ImageOutlineTest, LeavesTheRectangleToAreasThatAnOutlineWouldNotSave) {
    Image full(16, 16, math::Color::white());
    EXPECT_FALSE(ImageOutline::trace(full, full.getArea(), 8).has_value());
    EXPECT_FALSE(ImageOutline::trace(Image(16, 16), {0, 0, 16, 16}, 8).has_value());
}

TEST_F(ImageOutlineTest, RefusesAnAreaOutsideTheImageAndACountOfCornersOutsideItsRange) {
    const Image disc = makeDisc(16, 6.0F);
    EXPECT_THROW(static_cast<void>(ImageOutline::trace(disc, {8, 8, 16, 16}, 8)), std::invalid_argument);
    EXPECT_THROW(static_cast<void>(ImageOutline::trace(disc, {0, 0, 0, 16}, 8)), std::invalid_argument);
    EXPECT_THROW(static_cast<void>(ImageOutline::trace(disc, disc.getArea(), 2)), std::invalid_argument);
    EXPECT_THROW(static_cast<void>(ImageOutline::trace(disc, disc.getArea(), 9)), std::invalid_argument);
}

} // namespace haylen::graphics
