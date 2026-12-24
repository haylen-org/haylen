#include <gtest/gtest.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <utility>
#include <vector>

#include "gpu/support/GraphicsFixture.hpp"
#include "haylen/core/Result.hpp"
#include "haylen/graphics/Device.hpp"
#include "haylen/graphics/Image.hpp"
#include "haylen/graphics/Texture.hpp"
#include "haylen/graphics/TextureCompression.hpp"
#include "math/HalfFloat.hpp"

namespace haylen::graphics {

// Compresses textures on the device of each graphics API and reads the blocks back through its sampler, which decodes them as every draw does.
class GpuTextureCompressionTest : public test::GraphicsFixture {
  protected:
    using Format = gpu::Device::PixelFormat;

    // The most that the texels of the picture may differ from its blocks, as the root of the mean square over the channels that the format holds, in 255ths, and the same error of the encoder of the model tool at its fastest search, or 0 for a format that the tool does not encode.
    struct Bound {
        Format format;
        int channels;
        float error;
        float tool;
    };

    static constexpr int kSide = 64;
    static constexpr std::array<Bound, 10> kBounds{{
        {Format::Bc1, 3, 3.8F, 0.0F},
        {Format::Bc3, 4, 3.3F, 0.0F},
        {Format::Bc4, 1, 1.5F, 0.0F},
        {Format::Bc5, 2, 1.3F, 0.0F},
        {Format::Bc7, 4, 2.7F, 2.16F},
        {Format::Etc2Rgb8, 3, 9.0F, 0.0F},
        {Format::Etc2Rgba8, 4, 8.0F, 0.0F},
        {Format::EacR11, 1, 1.1F, 0.0F},
        {Format::EacRg11, 2, 1.1F, 0.0F},
        {Format::Astc4x4, 4, 2.6F, 2.05F},
    }};

    // The same error of the light of the picture in stops, of which the encoder of the tool reaches 0.22.
    static constexpr float kLightError = 0.1F;

    // How far past the error of the tool at its fastest search the blocks of the GPU may lie.
    static constexpr float kToolShare = 1.25F;

    // A texel of the picture, whose colors and alpha run across it behind the hard edge of a disc of one color.
    [[nodiscard]] static std::array<int, 4> getTexel(int x, int y) noexcept {
        const int across = x - kSide / 2;
        const int down = y - kSide / 2;
        if (across * across + down * down < 200) {
            return {230, 60, 40, 255};
        }

        return {x * 4, y * 4, 255 - (x + y) * 2, 255 - y * 2};
    }

    [[nodiscard]] static std::vector<std::uint8_t> makePicture() {
        std::vector<std::uint8_t> bytes;
        for (int texel = 0; texel < kSide * kSide; ++texel) {
            for (const int channel : getTexel(texel % kSide, texel / kSide)) {
                bytes.push_back(static_cast<std::uint8_t>(channel));
            }
        }

        return bytes;
    }

    [[nodiscard]] Texture makeTexture(int width, int height, Format format, std::span<const std::byte> bytes) {
        const std::array<std::span<const std::byte>, 1> levels{bytes};
        return getGraphics().createTexture(Device::TextureData{.width = width, .height = height, .format = format, .levels = levels}, {.mipmaps = false});
    }

    // The texture of one color in every texel.
    [[nodiscard]] Texture makeFlat(Format format, std::array<std::uint8_t, 4> color) {
        std::vector<std::uint8_t> bytes;
        for (int texel = 0; texel < 16; ++texel) {
            bytes.insert(bytes.end(), color.begin(), color.end());
        }

        return makeTexture(4, 4, format, std::as_bytes(std::span(bytes)));
    }

    [[nodiscard]] std::optional<Format> getFormat(const Texture& source, const TextureCompression& options) {
        return getGraphics().getCompressionSupport(source, options).format;
    }

    [[nodiscard]] Texture compress(const Texture& source, const TextureCompression& options) {
        std::optional<Texture> encoded;
        // clang-format off
        getGraphics().compressTexture(source, options, [&encoded](core::Result<Texture> texture) {
            EXPECT_TRUE(texture.isOk()) << texture.getFailure().message;
            encoded = texture.isOk() ? std::move(texture).getValue() : Texture();
        });
        // clang-format on
        finish(encoded);
        return encoded.value_or(Texture());
    }
};

// The blocks of every format that the device compresses into decode close to the picture, and as close as those of the encoder that prepares the textures of apps at its fastest search where it encodes the format.
TEST_P(GpuTextureCompressionTest, StaysCloseToThePictureInEveryFormat) {
    const std::vector<std::uint8_t> picture = makePicture();
    const Texture source = makeTexture(kSide, kSide, Format::Rgba8, std::as_bytes(std::span(picture)));
    int compressed = 0;
    for (const Bound& bound : kBounds) {
        const TextureCompression options{.format = bound.format};
        if (!getFormat(source, options)) {
            continue;
        }

        const Texture encoded = compress(source, options);
        ASSERT_TRUE(encoded.isValid());
        EXPECT_EQ(encoded.getFormat(), bound.format);
        const std::vector<float> read = readLight(encoded);
        ASSERT_EQ(read.size(), picture.size());
        double sum = 0.0;
        for (std::size_t texel = 0; texel < read.size(); texel += 4) {
            for (std::size_t channel = 0; channel < static_cast<std::size_t>(bound.channels); ++channel) {
                const double difference = static_cast<double>(read[texel + channel]) * 255.0 - static_cast<double>(picture[texel + channel]);
                sum += difference * difference;
            }
        }

        const double error = std::sqrt(sum / static_cast<double>(kSide * kSide * bound.channels));
        EXPECT_LE(error, bound.error) << core::EnumNames<Format>::name(bound.format);
        if (bound.tool > 0.0F) {
            EXPECT_LE(error, bound.tool * kToolShare) << core::EnumNames<Format>::name(bound.format);
        }

        ++compressed;
    }

    if (compressed == 0) {
        GTEST_SKIP() << "This device compresses no texture on its GPU.";
    }
}

// Light far brighter than white keeps its steps in the blocks of BC6H.
TEST_P(GpuTextureCompressionTest, KeepsTheLightOfAPicture) {
    std::vector<std::uint16_t> halves;
    std::vector<float> light;
    for (int texel = 0; texel < kSide * kSide; ++texel) {
        const std::array<int, 4> color = getTexel(texel % kSide, texel / kSide);
        for (std::size_t channel = 0; channel < 4; ++channel) {
            const float value = channel == 3 ? 1.0F : static_cast<float>(color[channel] + 1) / 16.0F;
            light.push_back(value);
            halves.push_back(math::HalfFloat::fromFloat(value));
        }
    }

    const Texture source = makeTexture(kSide, kSide, Format::Rgba16Float, std::as_bytes(std::span(halves)));
    if (!getFormat(source, {})) {
        GTEST_SKIP() << "This device compresses no texture of light on its GPU.";
    }

    const std::vector<float> read = readLight(compress(source, {}));
    ASSERT_EQ(read.size(), light.size());
    double sum = 0.0;
    for (std::size_t texel = 0; texel < read.size(); texel += 4) {
        for (std::size_t channel = 0; channel < 3; ++channel) {
            ASSERT_GT(read[texel + channel], 0.0F) << "Texel " << texel / 4;
            const double stops = std::log2(static_cast<double>(read[texel + channel]) / static_cast<double>(light[texel + channel]));
            sum += stops * stops;
        }
    }

    EXPECT_LE(std::sqrt(sum / static_cast<double>(kSide * kSide * 3)), kLightError);
}

// A color in the middle of the curve of sRGB keeps its bytes in the blocks of every format that decodes it, and the colors of a render target, which it holds multiplied by their alpha, arrive straight.
TEST_P(GpuTextureCompressionTest, KeepsTheCurveOfSrgbAndStraightColors) {
    const Texture source = makeFlat(Format::Rgba8Srgb, {128, 64, 200, 255});
    int compressed = 0;
    for (const Format format : {Format::Bc1, Format::Bc3, Format::Bc7, Format::Etc2Rgb8, Format::Etc2Rgba8, Format::Astc4x4}) {
        const TextureCompression options{.format = format};
        if (!getFormat(source, options)) {
            continue;
        }

        const Image image = readPixels(compress(source, options));
        EXPECT_TRUE(isNear(image.getPixel(1, 2), math::Color::fromRgba8(128, 64, 200, 255), 5)) << core::EnumNames<Format>::name(format);
        ++compressed;
    }

    if (compressed == 0) {
        GTEST_SKIP() << "This device compresses no texture on its GPU.";
    }

    const Image image = readPixels(compress(clearTarget(4, 4, Format::Rgba8, {0.4F, 0.2F, 0.0F, 0.5F}), {}));
    EXPECT_TRUE(isNear(image.getPixel(3, 0), {0.8F, 0.4F, 0.0F, 0.5F}, 3));
}

// The blocks of every face reach their own face and mip level, down to a level smaller than a block.
TEST_P(GpuTextureCompressionTest, PlacesTheBlocksOfEveryLevelAndLayer) {
    static constexpr int kFaces = 6;
    static constexpr int kLevels = 4;
    std::vector<std::vector<std::byte>> bytes(kLevels);
    for (int level = 0; level < kLevels; ++level) {
        const int side = 8 >> level;
        for (int texel = 0; texel < kFaces * side * side; ++texel) {
            for (const int channel : {texel / (side * side) * 40 + 20, level * 60 + 30, 90, 255}) {
                bytes[static_cast<std::size_t>(level)].push_back(static_cast<std::byte>(channel));
            }
        }
    }

    const std::vector<std::span<const std::byte>> levels(bytes.begin(), bytes.end());
    const Texture source = getGraphics().createTexture(Device::TextureData{.type = gpu::Device::TextureType::Cube, .width = 8, .height = 8, .layers = kFaces, .format = Format::Rgba8, .levels = levels}, {.mipmaps = true});
    if (!getFormat(source, {})) {
        GTEST_SKIP() << "This device compresses no texture on its GPU.";
    }

    const Texture encoded = compress(source, {});
    ASSERT_EQ(encoded.getMipLevels(), kLevels);
    for (int level = 0; level < kLevels; ++level) {
        for (int face = 0; face < kFaces; ++face) {
            const Image image = readPixels(encoded, {.mipLevel = level, .layer = face});
            const auto red = static_cast<std::uint8_t>(face * 40 + 20);
            const auto green = static_cast<std::uint8_t>(level * 60 + 30);
            EXPECT_TRUE(isNear(image.getPixel(image.getWidth() - 1, 0), math::Color::fromRgba8(red, green, 90, 255), 3)) << "Level " << level << ", face " << face;
        }
    }
}

// A texture that takes several frames holds the pixels of its source in every row, and takes those of another source later in the same texture.
TEST_P(GpuTextureCompressionTest, CompressesALargeTextureOverSeveralFramesIntoItsTarget) {
    static constexpr int kLargeWidth = 512;
    static constexpr int kLargeHeight = 1280;
    std::vector<std::uint8_t> bytes(static_cast<std::size_t>(kLargeWidth * kLargeHeight) * 4U, 255);
    Texture encoded;
    for (const int start : {0, 130}) {
        for (std::size_t texel = 0; texel < bytes.size() / 4U; ++texel) {
            const int row = static_cast<int>(texel) / kLargeWidth / 4;
            bytes[texel * 4U] = static_cast<std::uint8_t>((start + row) % 256);
            bytes[texel * 4U + 1U] = static_cast<std::uint8_t>(row * 7 % 256);
        }

        const Texture source = makeTexture(kLargeWidth, kLargeHeight, Format::Rgba8, std::as_bytes(std::span(bytes)));
        if (!getFormat(source, {})) {
            GTEST_SKIP() << "This device compresses no texture on its GPU.";
        }

        const Texture before = encoded;
        encoded = compress(source, {.target = encoded});
        ASSERT_TRUE(encoded.isValid());
        EXPECT_TRUE(!before.isValid() || encoded == before);
        const Image image = readPixels(encoded);
        for (int row = 0; row < kLargeHeight / 4; ++row) {
            const auto red = static_cast<std::uint8_t>((start + row) % 256);
            const auto green = static_cast<std::uint8_t>(row * 7 % 256);
            ASSERT_TRUE(isNear(image.getPixel(row, row * 4 + 1), math::Color::fromRgba8(red, green, 255, 255), 3)) << "Row of blocks " << row;
        }
    }
}

INSTANTIATE_TEST_SUITE_P(Devices, GpuTextureCompressionTest, ::testing::ValuesIn(test::GpuFixture::getTestedApis()), test::GpuFixture::nameApi);
GTEST_ALLOW_UNINSTANTIATED_PARAMETERIZED_TEST(GpuTextureCompressionTest);

} // namespace haylen::graphics
