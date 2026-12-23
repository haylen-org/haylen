#include <gtest/gtest.h>

#include <array>
#include <bit>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <optional>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>

#include "graphics/ExrWriter.hpp"
#include "graphics/HdrImage.hpp"
#include "graphics/KtxTexture.hpp"
#include "haylen/graphics/ImageDecoders.hpp"
#include "haylen/graphics/TextureImage.hpp"
#include "haylen/math/ColorSpace.hpp"
#include "math/HalfFloat.hpp"
#include "model/ExrConverter.hpp"
#include "model/ModelTool.hpp"
#include "model/TextureEncoder.hpp"
#include "support/TemporaryDirectory.hpp"
#include "support/TestFiles.hpp"

namespace haylen::tools::model {

// Writes OpenEXR images of float channels without compression, one scanline in each block, and reads back the half floats of the KTX2 textures that the content tool converts them into.
class ExrConverterTest : public ::testing::Test {
  protected:
    // A channel by its name and its values from the top row, one for each pixel.
    struct Channel {
        std::string name;
        std::vector<float> values;
    };

    // The channels go in the order of their names, as OpenEXR keeps them.
    static std::vector<std::uint8_t> exrFile(int width, int height, const std::vector<Channel>& channels, const std::optional<std::array<float, 8>>& chromaticities = std::nullopt) {
        std::vector<std::uint8_t> bytes{0x76, 0x2F, 0x31, 0x01};
        appendInt(bytes, 2);

        std::vector<std::uint8_t> list;
        for (const Channel& channel : channels) {
            list.insert(list.end(), channel.name.begin(), channel.name.end());
            list.push_back(0);
            appendInt(list, 2);
            appendInt(list, 0);
            appendInt(list, 1);
            appendInt(list, 1);
        }
        list.push_back(0);
        appendAttribute(bytes, "channels", "chlist", list);
        appendAttribute(bytes, "compression", "compression", {0});

        std::vector<std::uint8_t> window;
        for (const int value : {0, 0, width - 1, height - 1}) {
            appendInt(window, value);
        }
        appendAttribute(bytes, "dataWindow", "box2i", window);
        appendAttribute(bytes, "displayWindow", "box2i", window);
        appendAttribute(bytes, "lineOrder", "lineOrder", {0});
        appendAttribute(bytes, "pixelAspectRatio", "float", floats({1.0F}));
        appendAttribute(bytes, "screenWindowCenter", "v2f", floats({0.0F, 0.0F}));
        appendAttribute(bytes, "screenWindowWidth", "float", floats({1.0F}));
        if (chromaticities) {
            appendAttribute(bytes, "chromaticities", "chromaticities", floats(std::vector<float>(chromaticities->begin(), chromaticities->end())));
        }
        bytes.push_back(0);

        // The offset table names where the block of each scanline starts, and each block holds its row, its length and the values of every channel of the row.
        const std::size_t table = bytes.size();
        bytes.resize(table + static_cast<std::size_t>(height) * 8U);
        const auto columns = static_cast<std::size_t>(width);
        for (int row = 0; row < height; ++row) {
            const std::uint64_t offset = bytes.size();
            for (std::size_t index = 0; index < 8; ++index) {
                bytes[table + static_cast<std::size_t>(row) * 8U + index] = static_cast<std::uint8_t>((offset >> (8U * index)) & 0xFFU);
            }
            appendInt(bytes, row);
            appendInt(bytes, static_cast<int>(columns * channels.size() * 4U));
            for (const Channel& channel : channels) {
                const auto start = channel.values.begin() + static_cast<std::ptrdiff_t>(static_cast<std::size_t>(row) * columns);
                const std::vector<std::uint8_t> values = floats(std::vector<float>(start, start + static_cast<std::ptrdiff_t>(columns)));
                bytes.insert(bytes.end(), values.begin(), values.end());
            }
        }

        return bytes;
    }

    // The floats of each level of the texture that the content tool converted the image into, after it checked the size and the format of the texture.
    std::vector<std::vector<float>> convert(const std::vector<std::uint8_t>& image, int width, int height) {
        test::TestFiles::write(folder.getPath() / "sky.exr", image);
        const std::string input = (folder.getPath() / "sky.exr").generic_string();
        const std::string texturePath = (folder.getPath() / "sky.ktx2").generic_string();
        EXPECT_EQ(run({"texture", "--input", input, "--output", texturePath, "--mipmaps"}), 0) << errors.str();

        const graphics::TextureImage texture = graphics::TextureImage::decode(test::TestFiles::read(folder.getPath() / "sky.ktx2"), {}, gpu::Device::Capabilities{}, graphics::ImageDecoders{}, "sky.ktx2");
        EXPECT_EQ(texture.getWidth(), width);
        EXPECT_EQ(texture.getHeight(), height);
        EXPECT_EQ(texture.getFormat(), gpu::Device::PixelFormat::Rgba16Float);
        EXPECT_EQ(texture.getColorSpace(), graphics::Texture::ColorSpace::Linear);

        std::vector<std::vector<float>> levels;
        for (const std::vector<std::byte>& level : texture.getFileLevels()) {
            std::vector<float>& values = levels.emplace_back();
            for (std::size_t index = 0; index + 1 < level.size(); index += 2) {
                const auto bits = static_cast<std::uint16_t>(std::to_integer<unsigned>(level[index]) | (std::to_integer<unsigned>(level[index + 1]) << 8U));
                values.push_back(math::HalfFloat::toFloat(bits));
            }
        }

        return levels;
    }

    int run(const std::vector<std::string>& arguments) {
        output.str("");
        errors.str("");
        return ModelTool(output, errors).run(arguments);
    }

    static std::string refusal(const std::vector<std::uint8_t>& image, int maxSide = 16384) {
        try {
            static_cast<void>(ExrConverter::decode(image, maxSide, "skies/sky.exr"));
        } catch (const std::runtime_error& error) {
            return error.what();
        }

        return "No error.";
    }

    static void appendInt(std::vector<std::uint8_t>& bytes, int value) {
        const auto bits = static_cast<std::uint32_t>(value);
        for (std::uint32_t shift = 0; shift < 32; shift += 8) {
            bytes.push_back(static_cast<std::uint8_t>((bits >> shift) & 0xFFU));
        }
    }

    static void appendAttribute(std::vector<std::uint8_t>& bytes, const std::string& name, const std::string& type, const std::vector<std::uint8_t>& value) {
        bytes.insert(bytes.end(), name.begin(), name.end());
        bytes.push_back(0);
        bytes.insert(bytes.end(), type.begin(), type.end());
        bytes.push_back(0);
        appendInt(bytes, static_cast<int>(value.size()));
        bytes.insert(bytes.end(), value.begin(), value.end());
    }

    static std::vector<std::uint8_t> floats(const std::vector<float>& values) {
        std::vector<std::uint8_t> bytes;
        for (const float value : values) {
            const auto bits = std::bit_cast<std::uint32_t>(value);
            appendInt(bytes, static_cast<int>(bits));
        }

        return bytes;
    }

    test::TemporaryDirectory folder;
    std::ostringstream output;
    std::ostringstream errors;
};

// The light keeps its values past 1 with its alpha in the largest level, and every smaller level averages the light under it, down to one pixel.
TEST_F(ExrConverterTest, ConvertsTheLightOfAnImageIntoTheHalfFloatsOfATexture) {
    const std::vector<Channel> channels{{"A", {1.0F, 0.5F, 1.0F, 1.0F}}, {"B", {0.0F, 0.0F, 0.0F, 8.0F}}, {"G", {1.0F, 1.0F, 1.0F, 1.0F}}, {"R", {0.5F, 2.0F, 100.0F, 0.25F}}};
    const std::vector<std::vector<float>> levels = convert(exrFile(2, 2, channels), 2, 2);
    EXPECT_EQ(output.str(), "Wrote the texture of 2 by 2 pixels in half floats with 2 levels into \"" + (folder.getPath() / "sky.ktx2").generic_string() + "\".\n");
    ASSERT_EQ(levels.size(), 2U);
    EXPECT_EQ(levels[0], (std::vector<float>{0.5F, 1.0F, 0.0F, 1.0F, 4.0F, 2.0F, 0.0F, 0.5F, 100.0F, 1.0F, 0.0F, 1.0F, 0.25F, 1.0F, 8.0F, 1.0F}));

    // The smaller level weighs each color by its alpha.
    ASSERT_EQ(levels[1].size(), 4U);
    EXPECT_NEAR(levels[1][0], 25.6875F / 0.875F, 0.02F);
    EXPECT_NEAR(levels[1][1], 1.0F / 0.875F, 0.001F);
    EXPECT_NEAR(levels[1][2], 2.0F / 0.875F, 0.002F);
    EXPECT_EQ(levels[1][3], 0.875F);
}

// An alpha that the half floats of the texture round to 0 leaves the color as light that adds up, and the smallest alpha that they hold divides it, so no pixel and no average of pixels is infinite or not a number.
TEST_F(ExrConverterTest, KeepsEveryAlphaThatTheTextureCannotHoldFinite) {
    struct Case {
        float alpha;
        std::vector<float> texel;
    };
    const float smallest = 1.0F / math::HalfFloat::kSubnormalSteps;
    const std::vector<Case> cases{{1.0e-40F, {0.25F, -0.25F, 0.0F, 0.0F}}, {smallest * 0.25F, {0.25F, -0.25F, 0.0F, 0.0F}}, {-1.0F, {0.25F, -0.25F, 0.0F, 0.0F}}, {smallest, {0.25F / smallest, -0.25F / smallest, 0.0F, smallest}}};
    for (const Case& item : cases) {
        const std::vector<std::uint8_t> pixel = exrFile(1, 1, {{"A", {item.alpha}}, {"B", {0.0F}}, {"G", {-0.25F}}, {"R", {0.25F}}});
        EXPECT_EQ(ExrConverter::decode(pixel, 64, "glow.exr").takeLight(), item.texel) << "Alpha " << item.alpha;
    }

    // Two pixels whose colors have opposite signs and an alpha near 0 average to finite colors.
    const std::vector<std::vector<float>> levels = convert(exrFile(2, 1, {{"A", {1.0e-40F, 1.0e-40F}}, {"B", {0.0F, 0.0F}}, {"G", {1.0F, 1.0F}}, {"R", {0.5F, -0.5F}}}), 2, 1);
    ASSERT_EQ(levels.size(), 2U);
    EXPECT_EQ(levels[1], (std::vector<float>{0.0F, 1.0F, 0.0F, 0.0F}));
}

// The files that apps write read back value for value in half floats and in whole floats, in blocks of rows that shrink and in one that does not, with colors divided by the alpha that the file multiplies them by.
TEST_F(ExrConverterTest, ReadsTheImagesThatAppsWrite) {
    static constexpr int kWidth = 5;
    static constexpr int kHeight = 35;
    std::vector<float> light;
    for (int pixel = 0; pixel < kWidth * kHeight; ++pixel) {
        const float value = static_cast<float>(pixel % 7) * 0.25F;
        light.insert(light.end(), {value, -value, 100.0F, pixel % 2 == 0 ? 1.0F : 0.5F});
    }

    for (const graphics::ExrWriter::Precision precision : {graphics::ExrWriter::Precision::Half, graphics::ExrWriter::Precision::Float}) {
        const std::vector<std::uint8_t> file = graphics::ExrWriter::write(kWidth, kHeight, light, precision);
        EXPECT_LT(file.size(), light.size() * 2U) << "The blocks of the image did not shrink.";
        graphics::HdrImage read = ExrConverter::decode(file, 64, "shot.exr");
        ASSERT_EQ(read.getWidth(), kWidth);
        ASSERT_EQ(read.getHeight(), kHeight);
        const std::vector<float> values = std::move(read).takeLight();
        ASSERT_EQ(values.size(), light.size());
        for (std::size_t index = 0; index < light.size(); ++index) {
            const float alpha = light[index / 4 * 4 + 3];
            EXPECT_EQ(values[index], index % 4 == 3 ? alpha : light[index] / alpha) << "Value " << index;
        }
    }

    const std::vector<float> pixel{1.0F / 3.0F, 1234.5678F, 3.0e-7F, 1.0F};
    EXPECT_EQ(ExrConverter::decode(graphics::ExrWriter::write(1, 1, pixel, graphics::ExrWriter::Precision::Float), 64, "pixel.exr").takeLight(), pixel);
    EXPECT_THROW(static_cast<void>(graphics::ExrWriter::write(2, 1, pixel, graphics::ExrWriter::Precision::Half)), std::invalid_argument);
}

// An image of luminance alone is gray with an alpha of 1, and an image that declares the primaries of Display P3 reaches the primaries of sRGB, where a color that sRGB cannot show takes a channel below 0.
TEST_F(ExrConverterTest, ConvertsGrayImagesAndTheColorsOfOtherPrimaries) {
    const std::vector<std::vector<float>> gray = convert(exrFile(1, 1, {{"Y", {3.0F}}}), 1, 1);
    ASSERT_EQ(gray.size(), 1U);
    EXPECT_EQ(gray[0], (std::vector<float>{3.0F, 3.0F, 3.0F, 1.0F}));

    const std::array<float, 8> displayP3{0.680F, 0.320F, 0.265F, 0.690F, 0.150F, 0.060F, 0.3127F, 0.3290F};
    const std::vector<std::vector<float>> wide = convert(exrFile(1, 1, {{"B", {0.0F}}, {"G", {0.0F}}, {"R", {1.0F}}}, displayP3), 1, 1);
    ASSERT_EQ(wide.size(), 1U);
    const math::Color expected = math::ColorSpace::convert({1.0F, 0.0F, 0.0F, 1.0F}, math::ColorSpace::Kind::DisplayP3, math::ColorSpace::Kind::Srgb);
    EXPECT_NEAR(wide[0][0], expected.r, 0.004F);
    EXPECT_NEAR(wide[0][1], expected.g, 0.004F);
    EXPECT_NEAR(wide[0][2], expected.b, 0.004F);
    EXPECT_LT(wide[0][1], 0.0F);
}

// The light of an image keeps its range in UASTC HDR 4x4, in the blocks of ASTC HDR and in BC6H, which the engine reads on a device that samples them and transcodes from UASTC HDR on one that does not, while ETC1S keeps no such light.
TEST_F(ExrConverterTest, EncodesTheLightInTheFormatsOfHighDynamicRange) {
    const std::vector<std::uint8_t> image = exrFile(4, 4, {{"Y", std::vector<float>(16, 4.0F)}});
    gpu::Device::Capabilities device;
    device.getFormat(gpu::Device::PixelFormat::Astc4x4Hdr).sample = true;
    // clang-format off
    const auto read = [&](TextureEncoder::Format format) {
        const TextureEncoder::Result result = TextureEncoder::encode(image, std::array{format}, {.mipmaps = true}, 16384, "skies/sky.exr");
        return graphics::KtxTexture::read(result.file, 16384, device, "skies/sky.ktx2");
    };
    // clang-format on

    const graphics::KtxTexture astc = read(TextureEncoder::Format::Astc);
    EXPECT_EQ(astc.format, gpu::Device::PixelFormat::Astc4x4Hdr);
    EXPECT_EQ(astc.levels.size(), 3U);
    EXPECT_EQ(read(TextureEncoder::Format::Bc).format, gpu::Device::PixelFormat::Bc6hUfloat);
    EXPECT_EQ(read(TextureEncoder::Format::Uastc).format, gpu::Device::PixelFormat::Astc4x4Hdr);

    test::TestFiles::write(folder.getPath() / "sky.exr", image);
    EXPECT_EQ(run({"texture", "--input", (folder.getPath() / "sky.exr").generic_string(), "--output", (folder.getPath() / "sky.ktx2").generic_string(), "--formats", "etc1s"}), 1);
    EXPECT_NE(errors.str().find("makes a texture of 4 by 4 pixels of high dynamic range, which none of the formats \"etc1s\" holds."), std::string::npos) << errors.str();
}

// A file that is damaged, holds no color, holds a value that is not finite or is wider than the side that the caller names fails with a sentence that names it, and the tool names an input that it cannot read.
TEST_F(ExrConverterTest, RefusesImagesThatItCannotConvert) {
    EXPECT_EQ(refusal({0x76, 0x2F, 0x31, 0x01, 2, 0, 0, 0, 'x'}), "The OpenEXR image \"skies/sky.exr\" is damaged, or it is not an OpenEXR file.");
    EXPECT_EQ(refusal(exrFile(1, 1, {{"Z", {1.0F}}})), "The OpenEXR image \"skies/sky.exr\" holds no channels \"R\", \"G\" and \"B\" and no channel \"Y\" in its first part, so it has no color to convert.");
    EXPECT_EQ(refusal(exrFile(2, 1, {{"Y", {1.0F, std::numeric_limits<float>::quiet_NaN()}}})), "The OpenEXR image \"skies/sky.exr\" holds a value that is infinite, too large to convert or not a number at the pixel 1 of the row 0. Save it with finite values.");
    EXPECT_EQ(refusal(exrFile(1, 1, {{"Y", {1.0e30F}}})), "The OpenEXR image \"skies/sky.exr\" holds a value that is infinite, too large to convert or not a number at the pixel 0 of the row 0. Save it with finite values.");
    EXPECT_EQ(refusal(exrFile(20, 1, {{"Y", std::vector<float>(20, 1.0F)}}), 16), "The OpenEXR image \"skies/sky.exr\" of 20 by 1 pixels cannot be converted. The image may have from 1 to 16 pixels on a side.");

    const std::string missing = (folder.getPath() / "missing.exr").generic_string();
    EXPECT_EQ(run({"texture", "--input", missing, "--output", (folder.getPath() / "missing.ktx2").generic_string()}), 1);
    EXPECT_EQ(errors.str(), "Error: The image \"" + missing + "\" could not be read.\n");
}

} // namespace haylen::tools::model
