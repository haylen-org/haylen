#include <gtest/gtest.h>

#include <algorithm>
#include <array>
#include <bit>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <utility>
#include <vector>

#include "gpu/EmbeddedDevice.hpp"
#include "gpu/ImageInfo.hpp"
#include "gpu/support/CompressedBlocks.hpp"
#include "gpu/support/GpuFixture.hpp"
#include "graphics/KtxTexture.hpp"
#include "haylen/core/JobSystem.hpp"
#include "haylen/graphics/Device.hpp"
#include "haylen/graphics/Image.hpp"
#include "haylen/graphics/RenderTarget.hpp"
#include "haylen/graphics/Texture.hpp"
#include "haylen/graphics/TextureWriter.hpp"
#include "haylen/math/ColorSpace.hpp"
#include "math/HalfFloat.hpp"

namespace haylen::graphics {

// Reads the layers of textures back through the graphics device on the device of each graphics API, whose programs draw what a sampler sees into images that every device reads back.
class GpuTextureReadTest : public test::GpuFixture {
  protected:
    static constexpr int kSide = 4;
    static constexpr int kLevels = 3;

    void SetUp() override {
        GpuFixture::SetUp();
        if (IsSkipped() || HasFatalFailure()) {
            return;
        }

        wrapped = std::make_unique<Device>(std::make_unique<gpu::EmbeddedDevice>(device(), census), jobs);
    }

    void TearDown() override {
        wrapped.reset();
        GpuFixture::TearDown();
    }

    [[nodiscard]] Device& getGraphics() noexcept {
        return *wrapped;
    }

    [[nodiscard]] Image readPixels(const Texture& texture, Device::TextureLayer place = {}) {
        std::optional<Image> read;
        // clang-format off
        wrapped->readTexture(texture, place, [&read](std::optional<Image> image, const std::string& error) {
            EXPECT_TRUE(image.has_value()) << error;
            read = image ? std::move(image) : Image(1, 1, math::Color::transparent());
        });
        // clang-format on
        finish(read);
        return read.value_or(Image(1, 1, math::Color::transparent()));
    }

    [[nodiscard]] std::vector<float> readLight(const Texture& texture, Device::TextureLayer place = {}) {
        std::optional<std::vector<float>> read;
        // clang-format off
        wrapped->readTextureLight(texture, place, [&read](std::optional<Device::TargetLight> light, const std::string& error) {
            EXPECT_TRUE(light.has_value()) << error;
            read = light ? std::move(light->values) : std::vector<float>{};
        });
        // clang-format on
        finish(read);
        return read.value_or(std::vector<float>{});
    }

    [[nodiscard]] std::vector<std::uint8_t> writeFile(const Texture& texture, TextureWriter::Format format) {
        std::optional<std::vector<std::uint8_t>> written;
        // clang-format off
        TextureWriter::encode(*wrapped, jobs, texture, format, {}, [&written](std::optional<std::vector<std::uint8_t>> file, const std::string& error) {
            EXPECT_TRUE(file.has_value()) << error;
            written = file ? std::move(file) : std::vector<std::uint8_t>{};
        });
        // clang-format on
        finish(written);
        return written.value_or(std::vector<std::uint8_t>{});
    }

    // A target of one pixel that a pass cleared to the color, which it holds multiplied by its alpha.
    [[nodiscard]] Texture clearTarget(gpu::Device::PixelFormat format, math::Color color) {
        const RenderTarget target = wrapped->createRenderTarget(1, 1, {}, {.colors = {format}});
        const std::array<gpu::Device::ColorAttachment, 1> colors{{{.image = target.getColorAttachment(0), .clear = color}}};
        device().beginPass({.colors = colors, .label = "haylen-test-clear"});
        device().endPass();
        return target.getTexture();
    }

    // The four bytes of a texel of a layer of a level, which no other texel of a texture of the tests holds.
    [[nodiscard]] static std::array<std::uint8_t, 4> getTexel(int level, int layer, int x, int y) noexcept {
        return {static_cast<std::uint8_t>(x * 40 + 5), static_cast<std::uint8_t>(y * 40 + 7), static_cast<std::uint8_t>(layer * 18 + 3), static_cast<std::uint8_t>(level * 60 + 90)};
    }

    // Every level of a texture of RGBA8 of the type, whose volume halves its slices with each level.
    [[nodiscard]] Texture makeNumbered(gpu::Device::TextureType type, int layers) {
        const bool volume = type == gpu::Device::TextureType::Volume;
        std::vector<std::vector<std::byte>> levels(kLevels);
        for (int level = 0; level < kLevels; ++level) {
            const int side = std::max(1, kSide >> level);
            const int count = volume ? std::max(1, layers >> level) : layers;
            for (int layer = 0; layer < count; ++layer) {
                for (int y = 0; y < side; ++y) {
                    for (int x = 0; x < side; ++x) {
                        for (const std::uint8_t channel : getTexel(level, layer, x, y)) {
                            levels[static_cast<std::size_t>(level)].push_back(static_cast<std::byte>(channel));
                        }
                    }
                }
            }
        }

        const std::vector<std::span<const std::byte>> spans(levels.begin(), levels.end());
        return wrapped->createTexture({.type = type, .width = kSide, .height = kSide, .layers = volume ? 1 : layers, .depth = volume ? layers : 1, .levels = spans});
    }

    // Draws the reads that wait and plays frames until the one that fills the result arrived.
    template <typename Result> void finish(const std::optional<Result>& result) {
        wrapped->drawTextureReads();
        const auto deadline = std::chrono::steady_clock::now() + kReadTimeout;
        while (!result) {
            ASSERT_LT(std::chrono::steady_clock::now(), deadline) << "The read of the texture did not finish within " << kReadTimeout.count() << " seconds.";
            device().commit();
            wrapped->processReads(jobs);
            jobs.poll(std::chrono::milliseconds(1));
        }
    }

  private:
    core::JobSystem jobs{[](const std::string& error) { ADD_FAILURE() << error; }};
    gpu::EmbeddedDevice::Census census;
    std::unique_ptr<Device> wrapped;
};

// Each layer, face and slice of each mip level of every kind of texture reads the texels it holds, with the top row first.
TEST_P(GpuTextureReadTest, ReadsEveryLayerOfEveryKindOfTexture) {
    std::vector<std::pair<gpu::Device::TextureType, int>> kinds{{gpu::Device::TextureType::Flat, 1}, {gpu::Device::TextureType::Array, 3}, {gpu::Device::TextureType::Volume, 4}, {gpu::Device::TextureType::Cube, 6}};
    if (capabilities().cubeArrays) {
        kinds.emplace_back(gpu::Device::TextureType::CubeArray, 12);
    }

    for (const auto& [type, layers] : kinds) {
        const Texture texture = makeNumbered(type, layers);
        for (int level = 0; level < kLevels; ++level) {
            const int side = std::max(1, kSide >> level);
            const int count = type == gpu::Device::TextureType::Volume ? std::max(1, layers >> level) : layers;
            for (int layer = 0; layer < count; ++layer) {
                const Image image = readPixels(texture, {.mipLevel = level, .layer = layer});
                ASSERT_EQ(image.getWidth(), side);
                ASSERT_EQ(image.getHeight(), side);
                for (int y = 0; y < side; ++y) {
                    for (int x = 0; x < side; ++x) {
                        const std::array<std::uint8_t, 4> texel = getTexel(level, layer, x, y);
                        EXPECT_EQ(image.getPixel(x, y), math::Color::fromRgba8(texel[0], texel[1], texel[2], texel[3])) << Texture::typeName(type) << ", level " << level << ", layer " << layer << ", texel " << x << ", " << y;
                    }
                }
            }
        }
    }
}

// The light of a texture of floats reads each channel to the bit, brighter than white, negative, tiny and infinite alike, on a device that only reads images of 8 bits back as well.
TEST_P(GpuTextureReadTest, ReadsFloatsToTheBit) {
    if (!capabilities().getFormat(gpu::Device::PixelFormat::Rgba32Float).sample) {
        GTEST_SKIP() << "The device samples no texture of 32-bit floats.";
    }

    const std::array<float, 8> texels{1234.5678F, -0.1F, 3.0e-7F, 0.0F, std::numeric_limits<float>::infinity(), 1.0F, -65504.0F, 1.0F / 3.0F};
    const std::array<std::span<const std::byte>, 1> levels{std::as_bytes(std::span(texels))};
    const Texture texture = getGraphics().createTexture(Device::TextureData{.width = 2, .height = 1, .format = gpu::Device::PixelFormat::Rgba32Float, .levels = levels});
    const std::vector<float> light = readLight(texture);
    ASSERT_EQ(light.size(), texels.size());
    for (std::size_t index = 0; index < texels.size(); ++index) {
        EXPECT_EQ(std::bit_cast<std::uint32_t>(light[index]), std::bit_cast<std::uint32_t>(texels[index])) << "Channel " << index;
    }

    // The KTX2 file of the texture holds the same floats, in the bytes of its level.
    const KtxTexture read = KtxTexture::read(writeFile(texture, TextureWriter::Format::Ktx2), Image::kMaxSide, capabilities());
    EXPECT_EQ(read.format, gpu::Device::PixelFormat::Rgba32Float);
    EXPECT_TRUE(std::ranges::equal(read.levels.front(), std::as_bytes(std::span(texels))));
}

// The colors of a format of sRGB, which the sampler decodes, read back with their curve, in the bytes that the texture holds, and the light of a format of bytes reads them over 255.
TEST_P(GpuTextureReadTest, KeepsTheBytesOfFormatsOfSrgb) {
    std::array<std::uint8_t, 256 * 4> texels{};
    for (std::size_t index = 0; index < 256; ++index) {
        const auto value = static_cast<std::uint8_t>(index);
        texels[index * 4] = value;
        texels[index * 4 + 1] = static_cast<std::uint8_t>(255 - value);
        texels[index * 4 + 2] = 128;
        texels[index * 4 + 3] = value;
    }

    const std::array<std::span<const std::byte>, 1> levels{std::as_bytes(std::span(texels))};
    const Texture texture = getGraphics().createTexture(Device::TextureData{.width = 256, .height = 1, .format = gpu::Device::PixelFormat::Rgba8Srgb, .levels = levels});
    const Image image = readPixels(texture);
    ASSERT_EQ(image.getPixels().size(), texels.size());
    for (std::size_t index = 0; index < texels.size(); ++index) {
        EXPECT_NEAR(image.getPixels()[index], texels[index], 1) << "Channel " << index;
    }

    const std::vector<float> light = readLight(texture);
    ASSERT_EQ(light.size(), texels.size());
    EXPECT_NEAR(light[128U * 4U], 128.0F / 255.0F, 1.5F / 255.0F);
}

// A block of every compressed format that the device samples reads the color it decodes to, with the curve of sRGB for the formats that hold it.
TEST_P(GpuTextureReadTest, ReadsEveryCompressedFormat) {
    int read = 0;
    for (std::size_t index = 0; index < gpu::Device::kPixelFormatCount; ++index) {
        const auto format = static_cast<gpu::Device::PixelFormat>(index);
        if (!gpu::ImageInfo::isCompressed(format) || !capabilities().getFormat(format).sample) {
            continue;
        }

        const test::CompressedBlocks::Block block = test::CompressedBlocks::make(format);
        const gpu::ImageInfo::Block size = gpu::ImageInfo::getBlock(format);
        const std::array<std::span<const std::byte>, 1> levels{block.bytes};
        const Texture texture = getGraphics().createTexture(Device::TextureData{.width = size.width, .height = size.height, .format = format, .levels = levels});
        math::Color expected = block.sampled;
        if (gpu::ImageInfo::isSrgb(format)) {
            expected = {math::ColorSpace::encodeSrgb(expected.r), math::ColorSpace::encodeSrgb(expected.g), math::ColorSpace::encodeSrgb(expected.b), expected.a};
        }

        const std::vector<float> light = readLight(texture);
        ASSERT_EQ(light.size(), static_cast<std::size_t>(size.width * size.height) * 4);
        EXPECT_TRUE(isNear({light[0], light[1], light[2], light[3]}, expected, 3)) << core::EnumNames<gpu::Device::PixelFormat>::name(format);
        ++read;
    }

    if (read == 0) {
        GTEST_SKIP() << "The GPU of this device samples no block compressed format.";
    }
}

// The KTX2 file of a texture of every kind holds each layer of each level as the texture does, and reads back as the same texture.
TEST_P(GpuTextureReadTest, WritesEveryKindOfTextureIntoAFile) {
    std::vector<std::pair<gpu::Device::TextureType, int>> kinds{{gpu::Device::TextureType::Flat, 1}, {gpu::Device::TextureType::Array, 3}, {gpu::Device::TextureType::Volume, 4}, {gpu::Device::TextureType::Cube, 6}};
    if (capabilities().cubeArrays) {
        kinds.emplace_back(gpu::Device::TextureType::CubeArray, 12);
    }

    for (const auto& [type, layers] : kinds) {
        const KtxTexture read = KtxTexture::read(writeFile(makeNumbered(type, layers), TextureWriter::Format::Ktx2), Image::kMaxSide, capabilities());
        EXPECT_EQ(read.type, type);
        EXPECT_EQ(read.format, gpu::Device::PixelFormat::Rgba8Srgb);
        EXPECT_EQ(type == gpu::Device::TextureType::Volume ? read.depth : read.layers, layers);
        ASSERT_EQ(read.levels.size(), static_cast<std::size_t>(kLevels));
        for (int level = 0; level < kLevels; ++level) {
            const int side = std::max(1, kSide >> level);
            const std::vector<std::byte>& bytes = read.levels[static_cast<std::size_t>(level)];
            const auto layerBytes = static_cast<std::size_t>(side * side) * 4U;
            for (std::size_t offset = 0; offset < bytes.size(); offset += 4) {
                const auto layer = static_cast<int>(offset / layerBytes);
                const auto pixel = static_cast<int>(offset % layerBytes / 4U);
                const std::array<std::uint8_t, 4> texel = getTexel(level, layer, pixel % side, pixel / side);
                EXPECT_EQ(std::to_integer<int>(bytes[offset]), texel[0]) << Texture::typeName(type) << ", level " << level << ", byte " << offset;
                EXPECT_EQ(std::to_integer<int>(bytes[offset + 1]), texel[1]) << Texture::typeName(type) << ", level " << level << ", byte " << offset;
                EXPECT_EQ(std::to_integer<int>(bytes[offset + 2]), texel[2]) << Texture::typeName(type) << ", level " << level << ", byte " << offset;
                EXPECT_EQ(std::to_integer<int>(bytes[offset + 3]), texel[3]) << Texture::typeName(type) << ", level " << level << ", byte " << offset;
            }
        }
    }
}

// A render target of light, whose colors its passes multiply by their alpha, gives a KTX2 file of straight light, and a target of sRGB gives a PNG file of straight colors.
TEST_P(GpuTextureReadTest, WritesTheStraightColorsOfRenderTargets) {
    const gpu::Device::FormatSupport light = capabilities().getFormat(gpu::Device::PixelFormat::Rgba16Float);
    if (light.render && light.filter) {
        const KtxTexture read = KtxTexture::read(writeFile(clearTarget(gpu::Device::PixelFormat::Rgba16Float, {4.0F, 0.5F, 0.0F, 0.5F}), TextureWriter::Format::Ktx2), Image::kMaxSide, capabilities());
        ASSERT_EQ(read.format, gpu::Device::PixelFormat::Rgba16Float);
        ASSERT_EQ(read.levels.front().size(), 8U);
        const std::array<float, 4> expected{8.0F, 1.0F, 0.0F, 0.5F};
        for (std::size_t channel = 0; channel < expected.size(); ++channel) {
            const auto bits = static_cast<std::uint16_t>(std::to_integer<unsigned>(read.levels.front()[channel * 2]) | (std::to_integer<unsigned>(read.levels.front()[channel * 2 + 1]) << 8U));
            EXPECT_FLOAT_EQ(math::HalfFloat::toFloat(bits), expected[channel]) << "Channel " << channel;
        }
    }

    const Image image = Image::decode(writeFile(clearTarget(gpu::Device::PixelFormat::Rgba8, {0.5F, 0.0F, 0.0F, 0.5F}), TextureWriter::Format::Png));
    EXPECT_TRUE(isNear(image.getPixel(0, 0), {1.0F, 0.0F, 0.0F, 0.5F}, 2));
}

INSTANTIATE_TEST_SUITE_P(Devices, GpuTextureReadTest, ::testing::ValuesIn(test::GpuFixture::getTestedApis()), test::GpuFixture::nameApi);
GTEST_ALLOW_UNINSTANTIATED_PARAMETERIZED_TEST(GpuTextureReadTest);

} // namespace haylen::graphics
