#include <gtest/gtest.h>

#include <stdexcept>

#include "haylen/graphics/Image.hpp"
#include "haylen/graphics/ImageComparison.hpp"
#include "haylen/math/Color.hpp"

namespace haylen::graphics {

TEST(ImageComparisonTest, MatchesWhatLiesWithinTheTolerance) {
    const Image reference(8, 4, math::Color::fromHex(0x808080FFU));
    Image actual = reference;
    actual.setPixel(3, 2, math::Color::fromHex(0x828080FFU));

    const ImageComparison::Result result = ImageComparison::compare(actual, reference, {});
    EXPECT_TRUE(result.matches);
    EXPECT_EQ(result.differing, 0U);
    EXPECT_EQ(result.largest, 2);
    EXPECT_EQ(result.area, Image::Area{});
}

TEST(ImageComparisonTest, TellsHowManyPixelsDifferAndWhere) {
    const Image reference(10, 10, math::Color::black());
    Image actual = reference;
    actual.setPixel(2, 3, math::Color::white());
    actual.setPixel(6, 8, math::Color::white());

    const ImageComparison::Result result = ImageComparison::compare(actual, reference, {.channel = 2, .share = 0.01F});
    EXPECT_FALSE(result.matches);
    EXPECT_EQ(result.differing, 2U);
    EXPECT_FLOAT_EQ(result.share, 0.02F);
    EXPECT_EQ(result.largest, 255);
    EXPECT_EQ(result.area, (Image::Area{2, 3, 5, 6}));
    EXPECT_TRUE(ImageComparison::compare(actual, reference, {.channel = 2, .share = 0.02F}).matches);
}

// Nobody sees the color of a transparent pixel, so it never differs, while its alpha does.
TEST(ImageComparisonTest, ComparesTheColorsAsTheyShow) {
    const Image clearRed(4, 4, math::Color::fromHex(0xFF000000U));
    const Image clearBlue(4, 4, math::Color::fromHex(0x0000FF00U));
    EXPECT_EQ(ImageComparison::compare(clearRed, clearBlue, {.channel = 0}).largest, 0);

    const Image red(4, 4, math::Color::fromHex(0xFF0000FFU));
    EXPECT_FALSE(ImageComparison::compare(clearRed, red, {}).matches);
}

TEST(ImageComparisonTest, NeverMatchesAnImageOfAnotherSize) {
    const Image reference(4, 4, math::Color::white());
    const Image actual(4, 5, math::Color::white());
    const ImageComparison::Result result = ImageComparison::compare(actual, reference, {.channel = 255, .share = 1.0F});
    EXPECT_FALSE(result.matches);
    EXPECT_FLOAT_EQ(result.share, 1.0F);
    EXPECT_THROW(static_cast<void>(ImageComparison::makeDifference(actual, reference)), std::invalid_argument);
}

TEST(ImageComparisonTest, ShowsTheDifferenceOfEachPixelInGray) {
    const Image reference(2, 1, math::Color::fromHex(0x101010FFU));
    Image actual = reference;
    actual.setPixel(1, 0, math::Color::fromHex(0x105010FFU));

    const Image difference = ImageComparison::makeDifference(actual, reference);
    EXPECT_EQ(difference.getPixel(0, 0), math::Color::black());
    EXPECT_EQ(difference.getPixel(1, 0), math::Color::fromHex(0x404040FFU));
}

TEST(ImageComparisonTest, RefusesAToleranceThatNoPixelHas) {
    const Image image(1, 1);
    EXPECT_THROW(static_cast<void>(ImageComparison::compare(image, image, {.channel = -1})), std::invalid_argument);
    EXPECT_THROW(static_cast<void>(ImageComparison::compare(image, image, {.channel = 256})), std::invalid_argument);
    EXPECT_THROW(static_cast<void>(ImageComparison::compare(image, image, {.share = 1.5F})), std::invalid_argument);
}

} // namespace haylen::graphics
