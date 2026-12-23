#include <gtest/gtest.h>

#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <sstream>
#include <string>
#include <vector>

#include "graphics/KtxTexture.hpp"
#include "haylen/graphics/Image.hpp"
#include "model/ModelTool.hpp"
#include "model/TextureEncoder.hpp"
#include "support/TemporaryDirectory.hpp"
#include "support/TestFiles.hpp"

namespace haylen::tools::model {

// Encodes PNG images of 8 bits for each channel and reads the KTX2 files back as the textures of the engine read them.
class TextureEncoderTest : public ::testing::Test {
  protected:
    // A smooth gradient of red and green with a blue that steps, opaque, which every format keeps close.
    static graphics::Image gradient(int width, int height) {
        std::vector<std::uint8_t> pixels;
        for (int y = 0; y < height; ++y) {
            for (int x = 0; x < width; ++x) {
                pixels.insert(pixels.end(), {static_cast<std::uint8_t>(x * 255 / (width - 1)), static_cast<std::uint8_t>(y * 255 / (height - 1)), static_cast<std::uint8_t>(x < width / 2 ? 64 : 192), 255});
            }
        }

        return {width, height, std::move(pixels)};
    }

    static graphics::KtxTexture encode(const graphics::Image& image, TextureEncoder::Format format, const TextureEncoder::Options& options) {
        const std::vector<std::uint8_t> png = image.encodePng();
        const TextureEncoder::Result result = TextureEncoder::encode(png, std::array{format}, options, graphics::Image::kMaxSide, "images/gradient.png");
        return graphics::KtxTexture::read(result.file, graphics::Image::kMaxSide, {}, "images/gradient.ktx2");
    }

    // The mean difference of each channel between the pixels of the image and the bytes of the first level of a texture of 8 bits for each channel.
    static double meanError(const graphics::Image& image, const graphics::KtxTexture& texture) {
        const std::vector<std::byte>& level = texture.levels.front();
        const std::span<const std::uint8_t> pixels = image.getPixels();
        EXPECT_EQ(level.size(), pixels.size());
        double total = 0.0;
        for (std::size_t index = 0; index < pixels.size() && index < level.size(); ++index) {
            total += std::abs(static_cast<int>(std::to_integer<unsigned>(level[index])) - static_cast<int>(pixels[index]));
        }

        return total / static_cast<double>(pixels.size());
    }

    static unsigned byteAt(const graphics::KtxTexture& texture, std::size_t level, std::size_t index) {
        return std::to_integer<unsigned>(texture.levels.at(level).at(index));
    }

    int run(const std::vector<std::string>& arguments) {
        output.str("");
        errors.str("");
        return ModelTool(output, errors).run(arguments);
    }

    test::TemporaryDirectory folder;
    std::ostringstream output;
    std::ostringstream errors;
};

// Basis Universal transcodes on a device without a compressed format into the plain bytes of the image, and the other formats keep their own format with every mip level.
TEST_F(TextureEncoderTest, WritesEveryFormatInATextureThatTheEngineReads) {
    const graphics::Image image = gradient(24, 24);
    const graphics::KtxTexture uastc = encode(image, TextureEncoder::Format::Uastc, {.mipmaps = true});
    EXPECT_EQ(uastc.format, gpu::Device::PixelFormat::Rgba8Srgb);
    EXPECT_EQ(uastc.levels.size(), 5U);
    EXPECT_LT(meanError(image, uastc), 6.0);

    const graphics::KtxTexture etc1s = encode(image, TextureEncoder::Format::Etc1s, {.mipmaps = true});
    EXPECT_EQ(etc1s.format, gpu::Device::PixelFormat::Rgba8Srgb);
    EXPECT_EQ(etc1s.levels.size(), 5U);
    EXPECT_LT(meanError(image, etc1s), 16.0);

    const graphics::KtxTexture astc = encode(image, TextureEncoder::Format::Astc, {.quality = 0.5, .mipmaps = true});
    EXPECT_EQ(astc.format, gpu::Device::PixelFormat::Astc4x4Srgb);
    EXPECT_EQ(astc.levels.size(), 5U);
    EXPECT_EQ(encode(image, TextureEncoder::Format::Astc, {.quality = 0.3}).format, gpu::Device::PixelFormat::Astc6x6Srgb);
    EXPECT_EQ(encode(image, TextureEncoder::Format::Astc, {.quality = 0.1}).format, gpu::Device::PixelFormat::Astc8x8Srgb);

    const graphics::KtxTexture bc = encode(image, TextureEncoder::Format::Bc, {.mipmaps = true});
    EXPECT_EQ(bc.format, gpu::Device::PixelFormat::Bc7Srgb);
    EXPECT_EQ(bc.levels.size(), 5U);

    const graphics::KtxTexture plain = encode(image, TextureEncoder::Format::None, {.mipmaps = true});
    EXPECT_EQ(plain.format, gpu::Device::PixelFormat::Rgba8Srgb);
    EXPECT_EQ(plain.levels.size(), 5U);
    EXPECT_LE(meanError(image, plain), 0.01);
}

// The mip levels average the light of an image of sRGB and the values of a linear one, so a black and a white pixel average to the gray that the eye sees as half as bright in the first and to the middle value in the second.
TEST_F(TextureEncoderTest, AveragesTheLightOfSrgbAndTheValuesOfLinearImages) {
    const graphics::Image image(2, 1, std::vector<std::uint8_t>{0, 0, 0, 255, 255, 255, 255, 255});
    const graphics::KtxTexture srgb = encode(image, TextureEncoder::Format::None, {.mipmaps = true});
    EXPECT_EQ(srgb.format, gpu::Device::PixelFormat::Rgba8Srgb);
    EXPECT_EQ(byteAt(srgb, 1, 0), 188U);

    const graphics::KtxTexture linear = encode(image, TextureEncoder::Format::None, {.mipmaps = true, .colorSpace = TextureEncoder::ColorSpace::Linear});
    EXPECT_EQ(linear.format, gpu::Device::PixelFormat::Rgba8);
    EXPECT_EQ(byteAt(linear, 1, 0), 128U);
}

// Two directions that lean apart average to a shorter one, which the level gives the length of 1 again, and a normal map keeps linear values whatever its color space.
TEST_F(TextureEncoderTest, KeepsTheDirectionsOfANormalMapAtTheirLength) {
    const graphics::Image image(2, 1, std::vector<std::uint8_t>{218, 128, 218, 255, 38, 128, 218, 255});
    const graphics::KtxTexture texture = encode(image, TextureEncoder::Format::None, {.mipmaps = true, .normalMap = true});
    EXPECT_EQ(texture.format, gpu::Device::PixelFormat::Rgba8);
    ASSERT_EQ(texture.levels.size(), 2U);

    const auto toDirection = [&](std::size_t channel) { return static_cast<double>(byteAt(texture, 1, channel)) / 255.0 * 2.0 - 1.0; };
    const double length = std::hypot(toDirection(0), toDirection(1), toDirection(2));
    EXPECT_NEAR(length, 1.0, 0.02);
    EXPECT_NEAR(toDirection(2), 1.0, 0.02);
}

// The command line takes the keys of the profiles of textures, and a larger image halves until its longest side fits.
TEST_F(TextureEncoderTest, HalvesAnImageUntilItFitsItsLargestSize) {
    test::TestFiles::write(folder.getPath() / "wide.png", gradient(16, 8).encodePng());
    const std::string input = (folder.getPath() / "wide.png").generic_string();
    const std::string texturePath = (folder.getPath() / "wide.ktx2").generic_string();
    ASSERT_EQ(run({"texture", "--input", input, "--output", texturePath, "--max-size", "4", "--mipmaps", "--color-space", "linear"}), 0) << errors.str();
    EXPECT_EQ(output.str(), "Wrote the texture of 4 by 2 pixels in 8 bits for each channel with 3 levels into \"" + texturePath + "\".\n");

    const graphics::KtxTexture texture = graphics::KtxTexture::read(test::TestFiles::read(folder.getPath() / "wide.ktx2"), graphics::Image::kMaxSide, {}, "wide.ktx2");
    EXPECT_EQ(texture.width, 4);
    EXPECT_EQ(texture.height, 2);
    EXPECT_EQ(texture.format, gpu::Device::PixelFormat::Rgba8);
    EXPECT_EQ(texture.levels.size(), 3U);
}

// A texture takes the first format of the list that holds it: sides that are no multiples of 4 pixels hold no blocks, so the plain values at the end of the list take the image, and a list without them stops with the reason.
TEST_F(TextureEncoderTest, TakesTheFirstFormatThatHoldsTheImage) {
    test::TestFiles::write(folder.getPath() / "badge.png", gradient(6, 5).encodePng());
    const std::string input = (folder.getPath() / "badge.png").generic_string();
    const std::string texturePath = (folder.getPath() / "badge.ktx2").generic_string();
    ASSERT_EQ(run({"texture", "--input", input, "--output", texturePath, "--formats", "uastc,bc,none"}), 0) << errors.str();
    EXPECT_EQ(output.str(), "Wrote the texture of 6 by 5 pixels in 8 bits for each channel with 1 levels into \"" + texturePath + "\".\n");

    EXPECT_EQ(run({"texture", "--input", input, "--output", texturePath, "--formats", "uastc,bc"}), 1);
    EXPECT_NE(errors.str().find("which none of the formats \"uastc\", \"bc\" holds."), std::string::npos) << errors.str();
    EXPECT_EQ(run({"texture", "--input", input, "--output", texturePath, "--formats", "uastc,png"}), 1);
    EXPECT_EQ(errors.str(), "Error: The option \"--formats\" takes one of \"uastc\", \"etc1s\", \"astc\", \"bc\", \"none\", not \"png\".\n");
}

// A transparent pixel lends no color to the level under it, so the edge of a shape keeps its own color.
TEST_F(TextureEncoderTest, WeighsTheColorsOfAnImageByTheirAlpha) {
    const graphics::Image image(2, 1, std::vector<std::uint8_t>{255, 0, 0, 255, 0, 0, 255, 1});
    const graphics::KtxTexture texture = encode(image, TextureEncoder::Format::None, {.mipmaps = true});
    EXPECT_GT(byteAt(texture, 1, 0), 250U);
    EXPECT_LT(byteAt(texture, 1, 2), 20U);
    EXPECT_EQ(byteAt(texture, 1, 3), 128U);
}

} // namespace haylen::tools::model
