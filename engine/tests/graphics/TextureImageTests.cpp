#include <gtest/gtest.h>

#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <stdexcept>
#include <string>
#include <vector>

#include "haylen/graphics/Image.hpp"
#include "haylen/graphics/TextureImage.hpp"
#include "haylen/math/Color.hpp"
#include "haylen/math/ColorSpace.hpp"
#include "math/HalfFloat.hpp"
#include "support/TestFiles.hpp"

namespace haylen::graphics {

class TextureImageTest : public ::testing::Test {
  protected:
    // The byte of a channel of a color of linear light encoded with the curve of sRGB.
    [[nodiscard]] static std::uint8_t toByte(float linear) {
        return static_cast<std::uint8_t>(std::lround(math::ColorSpace::encodeSrgb(linear) * 255.0F));
    }

    // An image of one pixel of Display P3 that shows the color of sRGB of the bytes, the way a photo of Display P3 holds a color that sRGB also shows.
    [[nodiscard]] static Image paintInDisplayP3(std::uint8_t red, std::uint8_t green, std::uint8_t blue) {
        const math::Color linear{math::ColorSpace::decodeSrgb(red / 255.0F), math::ColorSpace::decodeSrgb(green / 255.0F), math::ColorSpace::decodeSrgb(blue / 255.0F), 1.0F};
        const math::Color wide = math::ColorSpace::convert(linear, math::ColorSpace::Kind::Srgb, math::ColorSpace::Kind::DisplayP3);
        return Image(1, 1, std::vector<std::uint8_t>{toByte(wide.r), toByte(wide.g), toByte(wide.b), 255});
    }

    [[nodiscard]] static float readHalf(const TextureImage& image, std::size_t channel) {
        return math::HalfFloat::toFloat(image.getHalfLevels().front()[channel]);
    }

    // A flat Radiance file of the size its header declares, whose pixels are the four bytes of RGBE each: a mantissa for red, green and blue and their shared exponent.
    [[nodiscard]] static std::vector<std::uint8_t> radianceFile(const std::string& size, const std::vector<std::uint8_t>& pixels) {
        const std::string header = "#?RADIANCE\nFORMAT=32-bit_rle_rgbe\n\n" + size + "\n";
        std::vector<std::uint8_t> bytes(header.begin(), header.end());
        bytes.insert(bytes.end(), pixels.begin(), pixels.end());
        return bytes;
    }

    // The sentence of the failure of a decode, or an empty text when the bytes decode.
    template <typename Decode> [[nodiscard]] static std::string refusal(Decode decode) {
        try {
            decode();
        } catch (const std::exception& error) {
            return error.what();
        }

        return {};
    }
};

// An image of sRGB keeps its bytes and the mipmaps that its options keep, made on the thread that prepares it.
TEST_F(TextureImageTest, KeepsTheBytesOfAnImageOfSrgb) {
    const TextureImage prepared = TextureImage::prepare(Image(8, 4, math::Color::fromHex(0xFF336699U)), {.mipmaps = true});
    EXPECT_EQ(prepared.getFormat(), gpu::Device::PixelFormat::Rgba8);
    EXPECT_EQ(prepared.getImage().getMipmaps().size(), 3U);
    EXPECT_EQ(prepared.getImage().getPixel(7, 3), math::Color::fromHex(0xFF336699U));
    EXPECT_TRUE(prepared.getHalfLevels().empty());

    const TextureImage decoded = TextureImage::decode(test::TestFiles::pngImage(4, 4, 0xFF0000FFU), {.colorSpace = Texture::ColorSpace::Linear});
    EXPECT_EQ(decoded.getFormat(), gpu::Device::PixelFormat::Rgba8);
    EXPECT_EQ(decoded.getWidth(), 4);
}

// A color that sRGB shows comes out of an image of Display P3 as the bytes that an image of sRGB holds for it, within the rounding of the bytes of Display P3, which a dark channel of a saturated color takes further, as each channel of sRGB mixes all three of Display P3.
TEST_F(TextureImageTest, BringsTheColorsOfDisplayP3ThatSrgbShowsToTheirBytesOfSrgb) {
    for (const auto& [red, green, blue] : std::vector<std::array<std::uint8_t, 3>>{{200, 100, 50}, {220, 60, 40}, {50, 90, 210}, {255, 255, 255}, {0, 0, 0}, {128, 128, 128}}) {
        const TextureImage prepared = TextureImage::prepare(paintInDisplayP3(red, green, blue), {.colorSpace = Texture::ColorSpace::DisplayP3});
        ASSERT_EQ(prepared.getFormat(), gpu::Device::PixelFormat::Rgba16Float);
        EXPECT_NEAR(readHalf(prepared, 0) * 255.0F, red, 1.0F);
        EXPECT_NEAR(readHalf(prepared, 1) * 255.0F, green, 1.0F);
        EXPECT_NEAR(readHalf(prepared, 2) * 255.0F, blue, 1.0F);
        EXPECT_FLOAT_EQ(readHalf(prepared, 3), 1.0F);
    }
}

// The pure red of Display P3 lies outside sRGB, so its values reach past 1 in red and below 0 in green and blue, as the curve of sRGB mirrored below 0 gives them.
TEST_F(TextureImageTest, KeepsTheColorsOfDisplayP3ThatSrgbCannotShow) {
    const TextureImage prepared = TextureImage::prepare(Image(2, 2, std::vector<std::uint8_t>(16, 0)), {.colorSpace = Texture::ColorSpace::DisplayP3});
    EXPECT_FLOAT_EQ(readHalf(prepared, 0), 0.0F);

    const TextureImage red = TextureImage::prepare(Image(4, 4, math::Color::fromHex(0xFF000080U)), {.filter = Texture::Filter::Linear, .colorSpace = Texture::ColorSpace::DisplayP3});
    const math::Color expected = math::ColorSpace::convert({1.0F, 0.0F, 0.0F, 1.0F}, math::ColorSpace::Kind::DisplayP3, math::ColorSpace::Kind::Srgb);
    EXPECT_GT(readHalf(red, 0), 1.0F);
    EXPECT_LT(readHalf(red, 1), 0.0F);
    EXPECT_NEAR(readHalf(red, 0), math::ColorSpace::encodeSrgb(expected.r), 0.002F);
    EXPECT_NEAR(readHalf(red, 1), math::ColorSpace::encodeSrgb(expected.g), 0.002F);
    EXPECT_NEAR(readHalf(red, 2), math::ColorSpace::encodeSrgb(expected.b), 0.002F);
    EXPECT_NEAR(readHalf(red, 3), 128.0F / 255.0F, 0.001F);

    // The mipmaps of a linear filter come along, each level half the one above it.
    ASSERT_EQ(red.getHalfLevels().size(), 3U);
    EXPECT_EQ(red.getHalfLevels()[1].size(), 16U);
    EXPECT_EQ(red.getHalfLevels()[2].size(), 4U);
    EXPECT_NEAR(math::HalfFloat::toFloat(red.getHalfLevels()[2][0]), readHalf(red, 0), 0.002F);
    EXPECT_TRUE(red.getImage().isEmpty());
}

// A Radiance file keeps its light as it is, past 1, as linear half floats, the light past the largest half float at that largest value, with mipmaps that average the light.
TEST_F(TextureImageTest, KeepsTheLinearLightOfARadianceImage) {
    // The pixels hold 1, 0.5 and 0.25, then 8 in red, then 65536 in red, past every half float, then black.
    const std::vector<std::uint8_t> pixels{128, 64, 32, 129, 128, 0, 0, 132, 128, 0, 0, 145, 0, 0, 0, 0, 128, 64, 32, 129, 128, 64, 32, 129, 128, 64, 32, 129, 128, 64, 32, 129};
    const TextureImage prepared = TextureImage::decode(radianceFile("-Y 2 +X 4", pixels), {.filter = Texture::Filter::Linear}, "sky/studio.hdr");
    ASSERT_EQ(prepared.getFormat(), gpu::Device::PixelFormat::Rgba16Float);
    EXPECT_EQ(prepared.getHalfColorSpace(), Texture::ColorSpace::Linear);
    EXPECT_EQ(prepared.getWidth(), 4);
    EXPECT_EQ(prepared.getHeight(), 2);
    EXPECT_FLOAT_EQ(readHalf(prepared, 0), 1.0F);
    EXPECT_FLOAT_EQ(readHalf(prepared, 1), 0.5F);
    EXPECT_FLOAT_EQ(readHalf(prepared, 2), 0.25F);
    EXPECT_FLOAT_EQ(readHalf(prepared, 3), 1.0F);
    EXPECT_FLOAT_EQ(readHalf(prepared, 4), 8.0F);
    EXPECT_FLOAT_EQ(readHalf(prepared, 8), math::HalfFloat::kLargest);

    // The first pixel of the second level averages the first two columns of both rows in light.
    ASSERT_EQ(prepared.getHalfLevels().size(), 3U);
    EXPECT_EQ(prepared.getHalfLevels()[1].size(), 8U);
    EXPECT_FLOAT_EQ(math::HalfFloat::toFloat(prepared.getHalfLevels()[1][0]), (1.0F + 8.0F + 1.0F + 1.0F) / 4.0F);
    EXPECT_EQ(prepared.getHalfLevels()[2].size(), 4U);
}

// A Radiance file takes only linear values, declares a size it may hold and holds every pixel it declares, and the pixels of an image of bytes are no place for its light.
TEST_F(TextureImageTest, RefusesRadianceImagesThatItCannotKeep) {
    const std::vector<std::uint8_t> pixel{128, 64, 32, 129};
    EXPECT_EQ(refusal([&] { (void)TextureImage::decode(radianceFile("-Y 1 +X 1", pixel), {.colorSpace = Texture::ColorSpace::Srgb}); }), "A texture of a Radiance \".hdr\" file holds linear light, so its color space is \"linear\".");
    EXPECT_EQ(refusal([&] { (void)TextureImage::decode(radianceFile("-Y 1 +X 20000", pixel), {}, "sky.hdr"); }), "The image \"sky.hdr\" of 20000 by 1 pixels cannot be decoded. The image may have from 1 to 16384 pixels on a side.");
    EXPECT_EQ(refusal([&] { (void)TextureImage::decode(radianceFile("-Y 2 +X 2", pixel), {}, "sky.hdr"); }), "The image \"sky.hdr\" is damaged: its pixels do not decode as the Radiance image of 2 by 2 pixels that its header declares.");
    EXPECT_EQ(refusal([&] { (void)TextureImage::decode(radianceFile("2 by 2", pixel), {}, "sky.hdr"); }), "The image \"sky.hdr\" is damaged, or it is not a Radiance \".hdr\" file.");
    EXPECT_EQ(refusal([&] { (void)Image::decode(radianceFile("-Y 1 +X 1", pixel), Image::kMaxSide, "sky.hdr"); }), "The image \"sky.hdr\" is a Radiance image of high dynamic range, whose light a texture keeps as half floats. Load it as a \"texture\" asset.");
}

} // namespace haylen::graphics
