#include <gtest/gtest.h>
#include <zstd.h>

#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <stdexcept>
#include <string>
#include <vector>

#include "gpu/ImageInfo.hpp"
#include "haylen/graphics/Image.hpp"
#include "haylen/graphics/ImageDecoders.hpp"
#include "haylen/graphics/TextureImage.hpp"
#include "haylen/math/Color.hpp"
#include "haylen/math/ColorSpace.hpp"
#include "math/HalfFloat.hpp"
#include "support/TestFiles.hpp"

namespace haylen::graphics {

class TextureImageTest : public ::testing::Test {
  protected:
    // A device that samples no compressed format, so a texture of Basis Universal takes its pixels uncompressed.
    static inline const gpu::Device::Capabilities kDevice{};
    static inline const ImageDecoders kDecoders{};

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

    // The shape of a KTX2 file: its Vulkan format, size, layers, faces, supercompression and the bytes of each level as it stores them, with the size of each level before supercompression.
    struct Ktx {
        std::uint32_t format = 97;
        std::uint32_t width = 2;
        std::uint32_t height = 2;
        std::uint32_t depth = 0;
        std::uint32_t layers = 0;
        std::uint32_t faces = 1;
        std::uint32_t supercompression = 0;
        std::vector<std::vector<std::uint8_t>> levels;
        std::vector<std::uint64_t> plainLengths{};
    };

    // The little-endian bytes of a number of the size.
    static void appendWord(std::vector<std::uint8_t>& bytes, std::uint64_t value, std::size_t size) {
        for (std::size_t index = 0; index < size; ++index) {
            bytes.push_back(static_cast<std::uint8_t>(value >> (8U * index)));
        }
    }

    // A KTX2 file of the shape, its levels after the header and the level index in the order of the index.
    [[nodiscard]] static std::vector<std::uint8_t> ktxFile(const Ktx& shape) {
        std::vector<std::uint8_t> bytes{0xAB, 'K', 'T', 'X', ' ', '2', '0', 0xBB, '\r', '\n', 0x1A, '\n'};
        for (const std::uint32_t value : {shape.format, 1U, shape.width, shape.height, shape.depth, shape.layers, shape.faces, static_cast<std::uint32_t>(shape.levels.size()), shape.supercompression, 0U, 0U, 0U, 0U}) {
            appendWord(bytes, value, 4);
        }
        appendWord(bytes, 0, 8);
        appendWord(bytes, 0, 8);

        std::uint64_t offset = bytes.size() + shape.levels.size() * 24U;
        for (std::size_t level = 0; level < shape.levels.size(); ++level) {
            appendWord(bytes, offset, 8);
            appendWord(bytes, shape.levels[level].size(), 8);
            appendWord(bytes, shape.plainLengths.empty() ? shape.levels[level].size() : shape.plainLengths[level], 8);
            offset += shape.levels[level].size();
        }
        for (const std::vector<std::uint8_t>& level : shape.levels) {
            bytes.insert(bytes.end(), level.begin(), level.end());
        }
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
    EXPECT_FALSE(prepared.isOpaque());
    EXPECT_TRUE(TextureImage::prepare(Image(8, 4, math::Color::fromHex(0x336699FFU)), {}).isOpaque());

    const TextureImage decoded = TextureImage::decode(test::TestFiles::pngImage(4, 4, 0xFF0000FFU), {.colorSpace = Texture::ColorSpace::Linear}, kDevice, kDecoders);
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
    const TextureImage prepared = TextureImage::decode(radianceFile("-Y 2 +X 4", pixels), {.filter = Texture::Filter::Linear}, kDevice, kDecoders, "sky/studio.hdr");
    ASSERT_EQ(prepared.getFormat(), gpu::Device::PixelFormat::Rgba16Float);
    EXPECT_EQ(prepared.getColorSpace(), Texture::ColorSpace::Linear);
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
    EXPECT_EQ(refusal([&] { static_cast<void>(TextureImage::decode(radianceFile("-Y 1 +X 1", pixel), {.colorSpace = Texture::ColorSpace::Srgb}, kDevice, kDecoders)); }), "A texture of an image of high dynamic range holds linear light, so its color space is \"linear\".");
    EXPECT_EQ(refusal([&] { static_cast<void>(TextureImage::decode(radianceFile("-Y 1 +X 20000", pixel), {}, kDevice, kDecoders, "sky.hdr")); }), "The image \"sky.hdr\" of 20000 by 1 pixels is too large to decode. The image may have at most 16384 pixels on a side.");
    EXPECT_EQ(refusal([&] { static_cast<void>(TextureImage::decode(radianceFile("-Y 2 +X 2", pixel), {}, kDevice, kDecoders, "sky.hdr")); }), "The image \"sky.hdr\" is damaged: its pixels do not decode as the Radiance image of 2 by 2 pixels that its header declares.");
    EXPECT_EQ(refusal([&] { static_cast<void>(TextureImage::decode(radianceFile("2 by 2", pixel), {}, kDevice, kDecoders, "sky.hdr")); }), "The image \"sky.hdr\" is damaged, or it is not a Radiance \".hdr\" file.");
    EXPECT_EQ(refusal([&] { static_cast<void>(kDecoders.decode(radianceFile("-Y 1 +X 1", pixel), Image::kMaxSide, "sky.hdr")); }), "The image \"sky.hdr\" is an image of high dynamic range, whose light a texture keeps as half floats. Load it as a \"texture\" asset.");
}

// Light that a caller decoded keeps its values past 1 as linear half floats, with mipmaps that average it, and only in linear light with four numbers for each pixel.
TEST_F(TextureImageTest, KeepsTheLinearLightThatItIsGiven) {
    const TextureImage prepared = TextureImage::fromLight(2, 1, {4.0F, 0.5F, 0.0F, 1.0F, 2.0F, 0.5F, 0.0F, 1.0F}, {.filter = Texture::Filter::Linear});
    ASSERT_EQ(prepared.getFormat(), gpu::Device::PixelFormat::Rgba16Float);
    EXPECT_EQ(prepared.getColorSpace(), Texture::ColorSpace::Linear);
    EXPECT_FLOAT_EQ(readHalf(prepared, 0), 4.0F);
    ASSERT_EQ(prepared.getHalfLevels().size(), 2U);
    EXPECT_FLOAT_EQ(math::HalfFloat::toFloat(prepared.getHalfLevels()[1][0]), 3.0F);
    EXPECT_EQ(TextureImage::fromLight(2, 1, std::vector<float>(8, 1.0F), {.mipmaps = false}).getHalfLevels().size(), 1U);
    EXPECT_EQ(refusal([] { static_cast<void>(TextureImage::fromLight(2, 1, std::vector<float>(4, 1.0F), {})); }), "A texture of light needs four numbers for each of its pixels, red, green, blue and alpha.");
    EXPECT_EQ(refusal([] { static_cast<void>(TextureImage::fromLight(0, 1, {}, {})); }), "A texture of light needs a width and a height from 1 to 16384 pixels.");
    EXPECT_EQ(refusal([] { static_cast<void>(TextureImage::fromLight(1, 1, std::vector<float>(4, 1.0F), {.colorSpace = Texture::ColorSpace::Srgb})); }), "A texture of light holds linear light, so its color space is \"linear\".");
}

// The pixels of a KTX2 texture stay on the GPU, so what decodes an image itself names the asset that loads it.
TEST_F(TextureImageTest, SendsAKtx2FileThatAnImageDecodesToTheTextureAsset) {
    const std::vector<std::uint8_t> file = ktxFile({.format = 43, .levels = {std::vector<std::uint8_t>(16, 200)}});
    EXPECT_EQ(refusal([&] { static_cast<void>(kDecoders.decode(file, 64, "ui/logo.png")); }), "The image \"ui/logo.png\" is a KTX2 texture, whose pixels only the GPU reads. Load it as a \"texture\" asset, and leave the images that the app decodes itself out of the profiles of \"textures\" of \"haylen.json\".");
}

// No device reads an OpenEXR image, so a texture of one sends the app to the KTX2 texture that its build writes beside it.
TEST_F(TextureImageTest, SendsAnOpenExrImageToTheTextureThatTheBuildWrites) {
    const std::vector<std::uint8_t> image{0x76, 0x2F, 0x31, 0x01, 2, 0, 0, 0};
    EXPECT_EQ(refusal([&] { static_cast<void>(TextureImage::decode(image, {}, kDevice, kDecoders, "skies/studio.exr")); }), "The image \"skies/studio.exr\" is an OpenEXR image, which the build of the app converts into the KTX2 texture of the same name with the extension \".ktx2\". Load that texture.");
}

// A KTX2 file brings its kind of texture, its format and its levels as the GPU takes them, each with every face, and a level stored with Zstandard decompresses to the size the file names.
TEST_F(TextureImageTest, ReadsTheLevelsOfAKtx2File) {
    std::vector<std::uint8_t> first(6U * 2U * 2U * 8U);
    for (std::size_t index = 0; index < first.size(); ++index) {
        first[index] = static_cast<std::uint8_t>(index);
    }
    const std::vector<std::uint8_t> second(6U * 8U, 7);
    const TextureImage cube = TextureImage::decode(ktxFile({.faces = 6, .levels = {first, second}}), {}, kDevice, kDecoders, "skies/studio.ktx2");
    EXPECT_EQ(cube.getType(), gpu::Device::TextureType::Cube);
    EXPECT_EQ(cube.getFormat(), gpu::Device::PixelFormat::Rgba16Float);
    EXPECT_EQ(cube.getColorSpace(), Texture::ColorSpace::Linear);
    EXPECT_EQ(cube.getLayers(), 6);
    ASSERT_EQ(cube.getFileLevels().size(), 2U);
    EXPECT_EQ(cube.getFileLevels()[0].size(), first.size());
    EXPECT_EQ(std::to_integer<int>(cube.getFileLevels()[0][95]), 95);
    EXPECT_EQ(std::to_integer<int>(cube.getFileLevels()[1][0]), 7);

    // An array of four layers of a format of sRGB, whose one level a supercompression of Zstandard holds.
    const std::vector<std::uint8_t> plain(4U * 2U * 2U * 4U, 200);
    std::vector<std::uint8_t> packed(ZSTD_compressBound(plain.size()));
    packed.resize(ZSTD_compress(packed.data(), packed.size(), plain.data(), plain.size(), 3));
    const TextureImage array = TextureImage::decode(ktxFile({.format = 43, .layers = 4, .supercompression = 2, .levels = {packed}, .plainLengths = {plain.size()}}), {}, kDevice, kDecoders);
    EXPECT_EQ(array.getType(), gpu::Device::TextureType::Array);
    EXPECT_EQ(array.getFormat(), gpu::Device::PixelFormat::Rgba8);
    EXPECT_EQ(array.getColorSpace(), Texture::ColorSpace::Srgb);
    EXPECT_EQ(array.getLayers(), 4);
    ASSERT_EQ(array.getFileLevels().size(), 1U);
    EXPECT_EQ(std::to_integer<int>(array.getFileLevels()[0].back()), 200);
}

// The colors of sRGB of a KTX2 file reach the shaders encoded, as those of every other image do, unless the renderer asks the sampler to decode them, and a format of plain values stays as it is.
TEST_F(TextureImageTest, SamplesTheColorsOfAKtx2FileAsTheRendererAsks) {
    using Sampling = TextureImage::Sampling;
    const std::vector<std::uint8_t> colors(2U * 2U * 4U, 200);
    const std::vector<std::uint8_t> file = ktxFile({.format = 43, .levels = {colors}});
    const TextureImage encoded = TextureImage::decode(file, {}, kDevice, kDecoders);
    EXPECT_EQ(encoded.getFormat(), gpu::Device::PixelFormat::Rgba8);
    EXPECT_EQ(encoded.getColorSpace(), Texture::ColorSpace::Srgb);
    const TextureImage decoded = TextureImage::decode(file, {}, kDevice, kDecoders, {}, Sampling::Decoded);
    EXPECT_EQ(decoded.getFormat(), gpu::Device::PixelFormat::Rgba8Srgb);
    EXPECT_EQ(decoded.getColorSpace(), Texture::ColorSpace::Srgb);

    using Format = gpu::Device::PixelFormat;
    EXPECT_EQ(gpu::ImageInfo::getEncoded(Format::Bc7Srgb), Format::Bc7);
    EXPECT_EQ(gpu::ImageInfo::getEncoded(Format::Astc12x12Srgb), Format::Astc12x12);
    EXPECT_EQ(gpu::ImageInfo::getEncoded(Format::Etc2Rgb8A1Srgb), Format::Etc2Rgb8A1);
    EXPECT_EQ(gpu::ImageInfo::getEncoded(Format::Rgba16Float), Format::Rgba16Float);
}

// A KTX2 file names a format and a supercompression that Haylen reads, and holds every level at the size its format gives it inside the data.
TEST_F(TextureImageTest, RefusesKtx2FilesThatItCannotRead) {
    const std::vector<std::uint8_t> level(2U * 2U * 8U);
    const auto read = [](const std::vector<std::uint8_t>& bytes) { return refusal([&] { static_cast<void>(TextureImage::decode(bytes, {}, kDevice, kDecoders, "sky.ktx2")); }); };
    EXPECT_EQ(read(ktxFile({.format = 1000, .levels = {level}})), "The texture \"sky.ktx2\" holds the Vulkan format 1000, which no texture of Haylen takes. Save it in a format of 8, 16 or 32 bits for each channel, in a format of BC, ETC2, EAC or ASTC, or in Basis Universal.");
    EXPECT_EQ(read(ktxFile({.supercompression = 1, .levels = {level}})), "The texture \"sky.ktx2\" is supercompressed in a way that Haylen does not read. Save it without supercompression or with Zstandard.");
    EXPECT_EQ(read(ktxFile({.width = 20000, .levels = {level}})), "The texture \"sky.ktx2\" of 20000 by 2 pixels cannot be read. A texture of a KTX2 file has from 1 to 16384 pixels on a side.");
    EXPECT_EQ(read(ktxFile({.levels = {std::vector<std::uint8_t>(16)}})), "The texture \"sky.ktx2\" is damaged, or it is not a KTX2 file.");
    EXPECT_EQ(read(ktxFile({.height = 4, .faces = 6, .levels = {level}})), "The texture \"sky.ktx2\" is damaged, or it is not a KTX2 file.");

    // A level whose offset reaches past the data, and a Zstandard level that names another size than its level holds.
    std::vector<std::uint8_t> cut = ktxFile({.levels = {level}});
    cut.resize(cut.size() - 1);
    EXPECT_EQ(read(cut), "The texture \"sky.ktx2\" is damaged, or it is not a KTX2 file.");
    std::vector<std::uint8_t> packed(ZSTD_compressBound(8));
    packed.resize(ZSTD_compress(packed.data(), packed.size(), level.data(), 8, 3));
    EXPECT_EQ(read(ktxFile({.supercompression = 2, .levels = {packed}, .plainLengths = {level.size()}})), "The texture \"sky.ktx2\" is damaged, or it is not a KTX2 file.");
}

} // namespace haylen::graphics
