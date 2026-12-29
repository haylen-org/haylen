#include <gtest/gtest.h>

#include <algorithm>
#include <array>
#include <bit>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <functional>
#include <initializer_list>
#include <ranges>
#include <span>
#include <string_view>
#include <utility>
#include <vector>

#include "core/EmbeddedFiles.hpp"
#include "gpu/ImageInfo.hpp"
#include "gpu/support/CompressedBlocks.hpp"
#include "gpu/support/GpuFixture.hpp"
#include "gpu/support/PlatformBuffer.hpp"
#include "graphics/KtxTexture.hpp"
#include "haylen/graphics/Image.hpp"
#include "haylen/math/ColorSpace.hpp"
#include "support/ContractRule.hpp"

namespace haylen::gpu {

class GpuTextureTest : public test::GpuFixture {
  protected:
    static constexpr math::Color kColor{0.8F, 0.4F, 0.2F, 0.6F};
    static constexpr std::size_t kBlockLevelBytes = 2 * Device::kBlockOffsetAlignment;
    static constexpr std::array<Device::PixelFormat, 13> kColorFormats{
        Device::PixelFormat::R8, Device::PixelFormat::Rg8, Device::PixelFormat::Rgba8, Device::PixelFormat::Rgba8Srgb, Device::PixelFormat::Bgra8, Device::PixelFormat::Rgb10A2, Device::PixelFormat::Rg11B10Float, Device::PixelFormat::R16Float, Device::PixelFormat::Rg16Float, Device::PixelFormat::Rgba16Float, Device::PixelFormat::R32Float, Device::PixelFormat::Rg32Float, Device::PixelFormat::Rgba32Float,
    };

    // The program that samples the format: the one that filters where the device filters the format, and the one that reads texels without filtering elsewhere.
    [[nodiscard]] std::string_view samplingProgram(Device::PixelFormat format) const noexcept {
        return capabilities().getFormat(format).filter ? "textured" : "unfilterable";
    }

    // The color of the tests as a format holds it, with the alpha of two bits of `Rgb10A2` at its largest and the missing alpha of `Rg11B10Float` as 1.
    [[nodiscard]] static math::Color storedColor(Device::PixelFormat format) noexcept {
        const bool opaque = format == Device::PixelFormat::Rgb10A2 || format == Device::PixelFormat::Rg11B10Float;
        return opaque ? math::Color{kColor.r, kColor.g, kColor.b, 1.0F} : kColor;
    }

    // Whether the format holds an alpha channel, without which its texels read an alpha of 1.
    [[nodiscard]] static bool hasAlpha(Device::PixelFormat format) noexcept {
        switch (format) {
        case Device::PixelFormat::R8:
        case Device::PixelFormat::Rg8:
        case Device::PixelFormat::Rg11B10Float:
        case Device::PixelFormat::R16Float:
        case Device::PixelFormat::Rg16Float:
        case Device::PixelFormat::R32Float:
        case Device::PixelFormat::Rg32Float:
            return false;
        default:
            return true;
        }
    }

    // What a draw samples from a texel of the color: the channels the format lacks read as 0 and its missing alpha as 1.
    [[nodiscard]] static math::Color sampledColor(Device::PixelFormat format) noexcept {
        const math::Color stored = storedColor(format);
        switch (format) {
        case Device::PixelFormat::R8:
        case Device::PixelFormat::R16Float:
        case Device::PixelFormat::R32Float:
            return {stored.r, 0.0F, 0.0F, 1.0F};
        case Device::PixelFormat::Rg8:
        case Device::PixelFormat::Rg16Float:
        case Device::PixelFormat::Rg32Float:
            return {stored.r, stored.g, 0.0F, 1.0F};
        default:
            return stored;
        }
    }

    [[nodiscard]] static std::uint16_t toHalf(float value) noexcept {
        const auto bits = std::bit_cast<std::uint32_t>(value);
        const std::uint32_t sign = (bits >> 16U) & 0x8000U;
        const int exponent = static_cast<int>((bits >> 23U) & 0xFFU) - 127 + 15;
        const std::uint32_t mantissa = (bits >> 13U) & 0x3FFU;

        if (exponent <= 0) {
            return static_cast<std::uint16_t>(sign);
        }

        return static_cast<std::uint16_t>(sign | (static_cast<std::uint32_t>(exponent) << 10U) | mantissa);
    }

    [[nodiscard]] static std::uint8_t toByte(float value) noexcept {
        return static_cast<std::uint8_t>(std::lround(value * 255.0F));
    }

    // The bytes of one texel of the color in the format.
    [[nodiscard]] static std::vector<std::byte> encode(Device::PixelFormat format) {
        const math::Color color = storedColor(format);
        const std::array<float, 4> channels{color.r, color.g, color.b, color.a};
        std::vector<std::byte> texel(ImageInfo::getRowBytes(format, 1));
        const auto put = [&texel](const auto& value, std::size_t offset) { std::memcpy(texel.data() + offset, &value, sizeof(value)); };
        switch (format) {
        case Device::PixelFormat::R8:
        case Device::PixelFormat::Rg8:
        case Device::PixelFormat::Rgba8:
        case Device::PixelFormat::Rgba8Srgb:
            for (std::size_t channel = 0; channel < texel.size(); ++channel) {
                put(toByte(channels[channel]), channel);
            }

            break;
        case Device::PixelFormat::Bgra8:
            put(std::array<std::uint8_t, 4>{toByte(color.b), toByte(color.g), toByte(color.r), toByte(color.a)}, 0);
            break;
        case Device::PixelFormat::Rgb10A2:
            put(static_cast<std::uint32_t>(std::lround(color.r * 1023.0F)) | (static_cast<std::uint32_t>(std::lround(color.g * 1023.0F)) << 10U) | (static_cast<std::uint32_t>(std::lround(color.b * 1023.0F)) << 20U) | (3U << 30U), 0);
            break;
        case Device::PixelFormat::Rg11B10Float:
            put(static_cast<std::uint32_t>(toHalf(color.r) >> 4U) | (static_cast<std::uint32_t>(toHalf(color.g) >> 4U) << 11U) | (static_cast<std::uint32_t>(toHalf(color.b) >> 5U) << 22U), 0);
            break;
        case Device::PixelFormat::R16Float:
        case Device::PixelFormat::Rg16Float:
        case Device::PixelFormat::Rgba16Float:
            for (std::size_t channel = 0; channel < texel.size() / 2; ++channel) {
                put(toHalf(channels[channel]), channel * 2);
            }

            break;
        default:
            for (std::size_t channel = 0; channel < texel.size() / 4; ++channel) {
                put(channels[channel], channel * 4);
            }

            break;
        }
        return texel;
    }

    // The texel of a level of RGBA8 in sRGB as the linear values that a draw samples from it.
    [[nodiscard]] static math::Color readSrgbTexel(std::span<const std::byte> level, std::size_t texel) {
        const std::span<const std::byte> bytes = level.subspan(texel * 4, 4);
        std::array<float, 4> channels{};
        for (std::size_t channel = 0; channel < channels.size(); ++channel) {
            channels[channel] = static_cast<float>(std::to_integer<int>(bytes[channel])) / 255.0F;
        }

        return {math::ColorSpace::decodeSrgb(channels[0]), math::ColorSpace::decodeSrgb(channels[1]), math::ColorSpace::decodeSrgb(channels[2]), channels[3]};
    }

    // Draws the texture into a target of the size with the program and the sampler, and reads it back.
    [[nodiscard]] Pixels sample(std::string_view name, Device::Image texture, Device::Sampler sampler, std::array<float, 4> lookup, int width = 1, int height = 1) {
        return sampleAll(name, std::span(&texture, 1), sampler, lookup, width, height);
    }

    // Draws with the textures at the slots of their places.
    [[nodiscard]] Pixels sampleAll(std::string_view name, std::span<const Device::Image> textures, Device::Sampler sampler, std::array<float, 4> lookup, int width, int height) {
        const Device::Image target = makeTarget(width, height);
        const std::array<Device::ColorTarget, 1> formats{};
        const Device::Pipeline pipeline = device().makePipeline({.program = program(name), .colors = formats, .label = "haylen-test-sample"});
        const std::array<Device::ColorAttachment, 1> colors{{{.image = target, .clear = math::Color::black()}}};
        device().beginPass({.colors = colors});
        device().applyPipeline(pipeline);
        Device::Bindings bindings;
        std::ranges::copy(textures, bindings.textures.begin());
        bindings.samplers[0] = sampler;
        device().applyBindings(bindings);
        device().applyUniforms(0, std::as_bytes(std::span(lookup)));
        device().draw(0, 3, 1);
        device().endPass();
        device().commit();
        const Pixels pixels = read(target, width, height);
        device().destroy(pipeline);
        return pixels;
    }

    // A flat texture of the rows of texels, the top row first, with one span per mip level.
    [[nodiscard]] Device::Image makeTexture(int width, int height, std::span<const std::span<const std::byte>> levels, Device::PixelFormat format = Device::PixelFormat::Rgba8, Device::TextureType type = Device::TextureType::Flat, int layers = 1) {
        return makeImage({.type = type, .width = width, .height = height, .layers = layers, .mipLevels = static_cast<int>(levels.size()), .format = format, .levels = levels, .label = "haylen-test-texture"});
    }

    // A texture of 64 by 64 pixels whose every mip level is one color, with a red of 32 for each level below the first, so the red that a draw samples tells the level of detail it read.
    [[nodiscard]] Device::Image makeLevelTexture() {
        std::vector<std::vector<std::byte>> pixels;
        for (int level = 0; level < 7; ++level) {
            const int side = 64 >> level;
            const math::Color color{static_cast<float>(level * 32) / 255.0F, 0.0F, 0.0F, 1.0F};
            const std::array<math::Color, 1> colors{color};
            pixels.push_back(fill(colors, side * side));
        }

        std::vector<std::span<const std::byte>> levels(pixels.begin(), pixels.end());
        return makeTexture(64, 64, levels);
    }

    [[nodiscard]] Device::Sampler makeSampler(const Device::SamplerDesc& desc) {
        const Device::Sampler sampler = device().makeSampler(desc);
        samplers.push_back(sampler);
        return sampler;
    }

    // The blocks of an image of three mip levels of the size, one block repeated, each level from a multiple of `kBlockLevelBytes` on and each row of blocks from a multiple of `Device::kBlockRowAlignment`, with every other byte set.
    [[nodiscard]] static std::vector<std::byte> makeBlockRows(Device::PixelFormat format, std::span<const std::byte> block, int width, int height) {
        std::vector<std::byte> bytes(3 * kBlockLevelBytes, std::byte{0xFF});
        for (int level = 0; level < 3; ++level) {
            const std::size_t rowBytes = ImageInfo::getRowBytes(format, width >> level);
            for (int row = 0; row < ImageInfo::getRowCount(format, height >> level); ++row) {
                const std::size_t start = static_cast<std::size_t>(level) * kBlockLevelBytes + static_cast<std::size_t>(row) * Device::kBlockRowAlignment;
                for (std::size_t offset = 0; offset < rowBytes; offset += block.size()) {
                    std::ranges::copy(block, bytes.begin() + static_cast<std::ptrdiff_t>(start + offset));
                }
            }
        }

        return bytes;
    }

    // The texels of layers of one color each, the first layer first.
    [[nodiscard]] static std::vector<std::byte> fill(std::span<const math::Color> colors, int texelsPerLayer) {
        std::vector<std::byte> bytes;
        for (const math::Color color : colors) {
            for (int texel = 0; texel < texelsPerLayer; ++texel) {
                for (const float channel : {color.r, color.g, color.b, color.a}) {
                    bytes.push_back(static_cast<std::byte>(toByte(channel)));
                }
            }
        }

        return bytes;
    }

    // A color of its own for each layer, from the six primaries and secondaries and then their halves.
    [[nodiscard]] static std::vector<math::Color> makeLayerColors(int count) {
        const std::array<math::Color, 6> bright{{{1.0F, 0.0F, 0.0F, 1.0F}, {0.0F, 1.0F, 0.0F, 1.0F}, {0.0F, 0.0F, 1.0F, 1.0F}, {1.0F, 1.0F, 0.0F, 1.0F}, {0.0F, 1.0F, 1.0F, 1.0F}, {1.0F, 0.0F, 1.0F, 1.0F}}};
        std::vector<math::Color> colors;
        for (int layer = 0; layer < count; ++layer) {
            const math::Color color = bright[static_cast<std::size_t>(layer % 6)];
            const float scale = layer < 6 ? 1.0F : 0.5F;
            colors.push_back({color.r * scale, color.g * scale, color.b * scale, 1.0F});
        }

        return colors;
    }

    // The RGBA8 texels of a pattern that differs in every texel, channel and layer, so a box filter of it tells each texel of the level below apart.
    [[nodiscard]] static std::vector<std::byte> makePattern(int width, int height, int layer) {
        std::vector<std::byte> bytes;
        for (int y = 0; y < height; ++y) {
            for (int x = 0; x < width; ++x) {
                for (int channel = 0; channel < 4; ++channel) {
                    const int value = ((x * 37) + (y * 91) + (layer * 53) + (channel * 71)) % 256;
                    bytes.push_back(static_cast<std::byte>(value));
                }
            }
        }

        return bytes;
    }

    // Makes a view that the test destroys when it ends, before the images it views.
    [[nodiscard]] Device::Image makeView(const Device::ViewDesc& desc) {
        const Device::Image view = device().makeView(desc);
        views.push_back(view);
        return view;
    }

    // Reads every texel of one layer or slice of a mip level of an image.
    [[nodiscard]] Pixels readLevel(Device::Image image, Device::TextureType type, Device::Sampler sampler, int level, int layer, int depth) {
        const int side = 8 >> level;
        if (type == Device::TextureType::Volume) {
            return sample("volume", image, sampler, {static_cast<float>(level), (static_cast<float>(layer) + 0.5F) / static_cast<float>(depth), 0.0F, 1.0F}, side, side);
        }

        const std::string_view name = type == Device::TextureType::Flat ? "textured" : "array";
        return sample(name, image, sampler, {static_cast<float>(level), static_cast<float>(layer), 0.0F, 1.0F}, side, side);
    }

    // Checks that a mip level of an image of 8 by 8 pixels averages the texels of the level above it, the 2 by 2 texels of each layer of an array and the 2 by 2 by 2 texels of a volume. A cube, whose texels a draw reaches only through directions, checks that its last level holds the mean of each face.
    void expectBoxFiltered(Device::Image image, Device::TextureType type, Device::Sampler sampler, int level, int layers) {
        if (type == Device::TextureType::Cube) {
            if (level != 3) {
                return;
            }

            for (int face = 0; face < 6; ++face) {
                const std::vector<std::byte> pattern = makePattern(8, 8, face);
                std::array<float, 4> mean{};
                for (std::size_t index = 0; index < pattern.size(); ++index) {
                    mean[index % 4] += static_cast<float>(std::to_integer<int>(pattern[index])) / (255.0F * 64.0F);
                }

                const math::Color expected{mean[0], mean[1], mean[2], mean[3]};
                EXPECT_TRUE(isNear(sample("cube", image, sampler, {static_cast<float>(level), static_cast<float>(face), 0.0F, 1.0F}).at(0, 0), expected, 3)) << "Face " << face;
            }

            return;
        }

        const bool volume = type == Device::TextureType::Volume;
        const int aboveDepth = volume ? std::max(1, layers >> (level - 1)) : 1;
        const int depth = volume ? std::max(1, layers >> level) : 1;
        const int count = volume ? depth : layers;
        const int side = 8 >> level;
        for (int layer = 0; layer < count; ++layer) {
            const Pixels below = readLevel(image, type, sampler, level, layer, depth);
            std::vector<Pixels> above;
            const int sources = volume ? std::min(2, aboveDepth) : 1;
            for (int source = 0; source < sources; ++source) {
                const int aboveLayer = volume ? (layer * 2) + source : layer;
                above.push_back(readLevel(image, type, sampler, level - 1, aboveLayer, aboveDepth));
            }

            for (int y = 0; y < side; ++y) {
                for (int x = 0; x < side; ++x) {
                    std::array<float, 4> sum{};
                    for (const Pixels& source : above) {
                        for (const auto& [dx, dy] : {std::pair{0, 0}, std::pair{1, 0}, std::pair{0, 1}, std::pair{1, 1}}) {
                            const math::Color texel = source.at((x * 2) + dx, (y * 2) + dy);
                            sum[0] += texel.r;
                            sum[1] += texel.g;
                            sum[2] += texel.b;
                            sum[3] += texel.a;
                        }
                    }

                    const auto texels = static_cast<float>(above.size() * 4);
                    const math::Color expected{sum[0] / texels, sum[1] / texels, sum[2] / texels, sum[3] / texels};
                    EXPECT_TRUE(isNear(below.at(x, y), expected)) << "Type " << static_cast<int>(type) << ", level " << level << ", layer " << layer << ", texel " << x << ", " << y;
                }
            }
        }
    }

    void TearDown() override {
        for (const Device::Image view : views) {
            device().destroy(view);
        }

        for (const Device::Sampler sampler : samplers) {
            device().destroy(sampler);
        }

        GpuFixture::TearDown();
    }

    static constexpr Device::SamplerDesc kNearest{.minification = Device::Filter::Nearest, .magnification = Device::Filter::Nearest};

    std::vector<Device::Sampler> samplers;
    std::vector<Device::Image> views;
};

TEST_P(GpuTextureTest, SamplesEveryFormatTheDeviceSupports) {
    ASSERT_TRUE(capabilities().getFormat(Device::PixelFormat::Rgba8).sample) << "Every device samples the format Rgba8, which the capabilities must mark.";
    const Device::Sampler sampler = makeSampler(kNearest);
    for (const Device::PixelFormat format : kColorFormats) {
        if (!capabilities().getFormat(format).sample) {
            continue;
        }

        const std::vector<std::byte> texel = encode(format);
        const std::array<std::span<const std::byte>, 1> levels{texel};
        const Device::Image immutable = makeTexture(1, 1, levels, format);

        std::vector<std::byte> texels;
        for (int index = 0; index < 64; ++index) {
            texels.insert(texels.end(), texel.begin(), texel.end());
        }

        const Device::Image dynamic = makeImage({.width = 8, .height = 8, .format = format, .kind = Device::ImageKind::Dynamic, .label = "haylen-test-dynamic"});
        const std::array<Device::ImageWrite, 1> writes{{{.image = dynamic, .region = {0, 0, 8, 8}, .pixels = texels}}};
        device().writeImages(writes);

        math::Color expected = sampledColor(format);
        if (format == Device::PixelFormat::Rgba8Srgb) {
            expected = {math::ColorSpace::decodeSrgb(expected.r), math::ColorSpace::decodeSrgb(expected.g), math::ColorSpace::decodeSrgb(expected.b), expected.a};
        }

        for (const Device::Image texture : {immutable, dynamic}) {
            const Pixels pixels = sample(samplingProgram(format), texture, sampler, {0.0F, 0.0F, 0.0F, 1.0F});
            EXPECT_TRUE(isNear(pixels.at(0, 0), expected, 3)) << (texture == dynamic ? "Dynamic " : "Immutable ") << static_cast<int>(format);
        }
    }
}

// Every block compressed format that the device samples, from the BC, ETC2, EAC and ASTC families, reads back the color of a block that decodes to one color, uploaded as the blocks it is, and the sRGB formats read it in linear values.
TEST_P(GpuTextureTest, SamplesEveryCompressedFormatTheDeviceSupports) {
    const Device::Sampler sampler = makeSampler(kNearest);
    int sampled = 0;
    for (std::size_t index = 0; index < Device::kPixelFormatCount; ++index) {
        const auto format = static_cast<Device::PixelFormat>(index);
        if (!ImageInfo::isCompressed(format) || !capabilities().getFormat(format).sample) {
            continue;
        }

        const test::CompressedBlocks::Block block = test::CompressedBlocks::make(format);
        const ImageInfo::Block size = ImageInfo::getBlock(format);
        const std::array<std::span<const std::byte>, 1> levels{block.bytes};
        const Device::Image texture = makeTexture(size.width, size.height, levels, format);
        const Pixels pixels = sample("textured", texture, sampler, {0.0F, 0.0F, 0.0F, 1.0F});
        EXPECT_TRUE(isNear(pixels.at(0, 0), block.sampled, 3)) << core::EnumNames<Device::PixelFormat>::kNames[index].first;
        ++sampled;
    }

    if (sampled == 0) {
        GTEST_SKIP() << "The GPU of this device samples no block compressed format.";
    }
}

// The blocks of a storage buffer reach every mip level of a dynamic image in rows of 256 bytes, down to a level smaller than a block, and the layers of an array and the faces of a cube, in every format that the device copies blocks into, and the bytes between the rows and the levels reach no texel.
TEST_P(GpuTextureTest, CopiesBlocksFromABufferIntoEveryLevelAndLayer) {
    const Device::Sampler sampler = makeSampler(kNearest);
    const std::array<std::pair<Device::TextureType, std::string_view>, 3> shapes{{{Device::TextureType::Flat, "textured"}, {Device::TextureType::Array, "array"}, {Device::TextureType::Cube, "cube"}}};
    int copied = 0;
    for (std::size_t index = 0; index < Device::kPixelFormatCount; ++index) {
        const auto format = static_cast<Device::PixelFormat>(index);
        if (!capabilities().getFormat(format).blockCopies) {
            continue;
        }

        const test::CompressedBlocks::Block block = test::CompressedBlocks::make(format);
        const ImageInfo::Block size = ImageInfo::getBlock(format);
        const std::vector<std::byte> bytes = makeBlockRows(format, block.bytes, size.width * 2, size.height * 2);
        const Device::Buffer buffer = device().makeBuffer({.data = bytes, .usage = {.storage = true, .copySource = true}, .label = "haylen-test-blocks"});
        for (const auto& [type, name] : shapes) {
            if (type == Device::TextureType::Cube && size.width != size.height) {
                continue;
            }

            const int layers = type == Device::TextureType::Flat ? 1 : type == Device::TextureType::Array ? 2 : 6;
            const Device::Image texture = makeImage({.type = type, .width = size.width * 2, .height = size.height * 2, .layers = layers, .mipLevels = 3, .format = format, .kind = Device::ImageKind::Dynamic, .label = "haylen-test-copied-blocks"});
            for (int layer = 0; layer < layers; ++layer) {
                for (int level = 0; level < 3; ++level) {
                    device().copyBlocks(buffer, static_cast<std::size_t>(level) * kBlockLevelBytes, texture, level, layer);
                }
            }

            for (int level = 0; level < 3; ++level) {
                const int width = (size.width * 2) >> level;
                const int height = (size.height * 2) >> level;
                const Pixels pixels = sample(name, texture, sampler, {static_cast<float>(level), static_cast<float>(layers - 1), 0.0F, 1.0F}, width, height);
                for (int texel = 0; texel < width * height; ++texel) {
                    EXPECT_TRUE(isNear(pixels.at(texel % width, texel / width), block.sampled, 3)) << core::EnumNames<Device::PixelFormat>::kNames[index].first << ", " << name << ", level " << level << ", texel " << texel;
                }
            }
        }

        device().destroy(buffer);
        ++copied;
    }

    if (copied == 0) {
        GTEST_SKIP() << "This device copies no blocks from a buffer into a compressed image.";
    }
}

// The textures of Basis Universal, opaque in ETC1S with its mipmaps and with alpha in UASTC, transcode to the best format that the device samples, and every level reads back the pixels that the transcode to plain pixels gives, in linear values.
TEST_P(GpuTextureTest, SamplesTheBasisTexturesThatItTranscodesForTheDevice) {
    const Device::Sampler sampler = makeSampler(kNearest);
    for (const std::span<const std::uint8_t> file : {core::EmbeddedFiles::getBasisOpaqueTexture(), core::EmbeddedFiles::getBasisAlphaTexture()}) {
        const graphics::KtxTexture texture = graphics::KtxTexture::read(file, graphics::Image::kMaxSide, capabilities());
        const graphics::KtxTexture pixels = graphics::KtxTexture::read(file, graphics::Image::kMaxSide, {});
        ASSERT_EQ(pixels.format, Device::PixelFormat::Rgba8Srgb);
        ASSERT_EQ(texture.levels.size(), pixels.levels.size());

        const std::vector<std::span<const std::byte>> levels(texture.levels.begin(), texture.levels.end());
        const Device::Image image = makeTexture(texture.width, texture.height, levels, texture.format);
        for (std::size_t level = 0; level < levels.size(); ++level) {
            const int width = std::max(texture.width >> level, 1);
            const int height = std::max(texture.height >> level, 1);
            const Pixels sampled = sample("textured", image, sampler, {static_cast<float>(level), 0.0F, 0.0F, 1.0F}, width, height);
            for (int y = 0; y < height; ++y) {
                for (int x = 0; x < width; ++x) {
                    const auto texel = static_cast<std::size_t>(y * width + x);
                    const math::Color expected = readSrgbTexel(pixels.levels[level], texel);
                    EXPECT_TRUE(isNear(sampled.at(x, y), expected, 10)) << core::EnumNames<Device::PixelFormat>::name(texture.format) << ", level " << level << ", texel " << x << ", " << y;
                }
            }
        }
    }
}

// Every color format that the device marks filterable blends its texels with a linear filter. A row of an empty texel and a texel of the color, drawn four pixels wide, takes three quarters of the color at its third pixel, while the channels the format lacks keep their defaults.
TEST_P(GpuTextureTest, FiltersEveryFormatTheDeviceFilters) {
    ASSERT_TRUE(capabilities().getFormat(Device::PixelFormat::Rgba8).filter) << "Every device filters the format Rgba8, which the capabilities must mark.";
    const Device::Sampler sampler = makeSampler({});
    for (const Device::PixelFormat format : kColorFormats) {
        if (!capabilities().getFormat(format).filter) {
            continue;
        }

        std::vector<std::byte> texels(ImageInfo::getRowBytes(format, 1));
        const std::vector<std::byte> texel = encode(format);
        texels.insert(texels.end(), texel.begin(), texel.end());
        const std::array<std::span<const std::byte>, 1> levels{texels};
        const Device::Image texture = makeTexture(2, 1, levels, format);

        math::Color full = sampledColor(format);
        if (format == Device::PixelFormat::Rgba8Srgb) {
            full = {math::ColorSpace::decodeSrgb(full.r), math::ColorSpace::decodeSrgb(full.g), math::ColorSpace::decodeSrgb(full.b), full.a};
        }

        const math::Color empty = hasAlpha(format) ? math::Color::transparent() : math::Color{0.0F, 0.0F, 0.0F, 1.0F};
        const math::Color expected{empty.r + (full.r - empty.r) * 0.75F, empty.g + (full.g - empty.g) * 0.75F, empty.b + (full.b - empty.b) * 0.75F, empty.a + (full.a - empty.a) * 0.75F};
        const Pixels pixels = sample("textured", texture, sampler, {0.0F, 0.0F, 0.0F, 1.0F}, 4, 1);
        EXPECT_TRUE(isNear(pixels.at(2, 0), expected, 3)) << static_cast<int>(format);
    }
}

// Every color format that the device renders and samples takes the clear of a pass, which a draw samples back.
TEST_P(GpuTextureTest, RendersIntoEveryFormatTheDeviceRenders) {
    ASSERT_TRUE(capabilities().getFormat(Device::PixelFormat::Rgba8).render) << "Every device renders into the format Rgba8, which the capabilities must mark.";
    const Device::Sampler sampler = makeSampler(kNearest);
    for (const Device::PixelFormat format : kColorFormats) {
        const auto index = static_cast<std::size_t>(format);
        if (!capabilities().formats[index].render || !capabilities().formats[index].sample) {
            continue;
        }

        const Device::Image target = makeTarget(1, 1, format);
        const std::array<Device::ColorAttachment, 1> colors{{{.image = target, .clear = storedColor(format)}}};
        device().beginPass({.colors = colors});
        device().endPass();
        const Pixels pixels = sample(samplingProgram(format), target, sampler, {0.0F, 0.0F, 0.0F, 1.0F});
        EXPECT_TRUE(isNear(pixels.at(0, 0), sampledColor(format), 3)) << static_cast<int>(format);
    }
}

// Every color format that the device renders reads back as RGBA8, with the channels it lacks as 0 and its missing alpha as 1, also the float formats of OpenGL ES and WebGL2. The bytes of an sRGB target hold its encoded values, which the test leaves out.
TEST_P(GpuTextureTest, ReadsBackEveryFormatTheDeviceRenders) {
    for (const Device::PixelFormat format : kColorFormats) {
        const auto index = static_cast<std::size_t>(format);
        if (!capabilities().formats[index].render || format == Device::PixelFormat::Rgba8Srgb) {
            continue;
        }

        const Device::Image target = makeTarget(1, 1, format);
        const std::array<Device::ColorAttachment, 1> colors{{{.image = target, .clear = storedColor(format)}}};
        device().beginPass({.colors = colors});
        device().endPass();
        device().commit();
        EXPECT_TRUE(isNear(read(target, 1, 1).at(0, 0), sampledColor(format), 3)) << static_cast<int>(format);
    }
}

// A read of a volume render target copies its first slice on every device, also after passes drew into the slices behind it, which keep their own colors.
TEST_P(GpuTextureTest, ReadsTheFirstSliceOfAVolumeRenderTarget) {
    const std::array<math::Color, 3> slices{math::Color{1.0F, 0.0F, 0.0F, 1.0F}, math::Color{0.0F, 1.0F, 0.0F, 1.0F}, math::Color{0.0F, 0.0F, 1.0F, 1.0F}};
    const Device::Image volume = makeImage({.type = Device::TextureType::Volume, .width = 4, .height = 4, .layers = 3, .kind = Device::ImageKind::RenderTarget, .label = "haylen-test-volume-target"});
    for (int slice = 0; slice < 3; ++slice) {
        const std::array<Device::ColorAttachment, 1> colors{{{.image = volume, .layer = slice, .clear = slices[static_cast<std::size_t>(slice)]}}};
        device().beginPass({.colors = colors});
        device().endPass();
    }

    device().commit();
    const Pixels first = read(volume, 4, 4);
    for (int y = 0; y < 4; ++y) {
        for (int x = 0; x < 4; ++x) {
            EXPECT_TRUE(isNear(first.at(x, y), slices[0])) << "Pixel " << x << ", " << y;
        }
    }

    const Device::Sampler sampler = makeSampler(kNearest);
    EXPECT_TRUE(isNear(sample("volume", volume, sampler, {0.0F, 2.5F / 3.0F, 0.0F, 1.0F}).at(0, 0), slices[2]));
}

// Every color format that takes more samples than one draws with them and resolves into a target of one sample, which a draw samples back, so a count that the device reports is a count it draws with.
TEST_P(GpuTextureTest, ResolvesEveryFormatWithTheSampleCountsTheDeviceReports) {
    const Device::Sampler sampler = makeSampler(kNearest);
    for (const Device::PixelFormat format : kColorFormats) {
        const auto index = static_cast<std::size_t>(format);
        if (!capabilities().formats[index].sample) {
            continue;
        }

        for (const int samples : {2, 4, 8}) {
            if ((capabilities().formats[index].sampleCounts & static_cast<unsigned>(samples)) == 0) {
                continue;
            }

            const Device::Image multisampled = makeTarget(1, 1, format, samples);
            const Device::Image resolved = makeTarget(1, 1, format);
            const std::array<Device::ColorAttachment, 1> colors{{{.image = multisampled, .store = Device::Store::Discard, .clear = storedColor(format), .resolve = resolved}}};
            device().beginPass({.colors = colors});
            device().endPass();
            const Pixels pixels = sample(samplingProgram(format), resolved, sampler, {0.0F, 0.0F, 0.0F, 1.0F});
            EXPECT_TRUE(isNear(pixels.at(0, 0), sampledColor(format), 3)) << static_cast<int>(format) << " with " << samples << " samples";
        }
    }
}

// Arrays, volumes and cubes read the layer, the slice and the face that a draw asks for.
TEST_P(GpuTextureTest, SamplesArraysVolumesAndCubes) {
    const Device::Sampler sampler = makeSampler(kNearest);
    const std::array<math::Color, 6> colors{{{1.0F, 0.0F, 0.0F, 1.0F}, {0.0F, 1.0F, 0.0F, 1.0F}, {0.0F, 0.0F, 1.0F, 1.0F}, {1.0F, 1.0F, 0.0F, 1.0F}, {0.0F, 1.0F, 1.0F, 1.0F}, {1.0F, 0.0F, 1.0F, 1.0F}}};

    const std::vector<std::byte> layerTexels = fill(std::span(colors).first(3), 4);
    const std::array<std::span<const std::byte>, 1> layerLevels{layerTexels};
    const Device::Image layers = makeTexture(2, 2, layerLevels, Device::PixelFormat::Rgba8, Device::TextureType::Array, 3);
    for (int layer = 0; layer < 3; ++layer) {
        EXPECT_TRUE(isNear(sample("array", layers, sampler, {0.0F, static_cast<float>(layer), 0.0F, 1.0F}).at(0, 0), colors[static_cast<std::size_t>(layer)])) << "Layer " << layer;
    }

    const std::vector<std::byte> sliceTexels = fill(std::span(colors).first(4), 4);
    const std::array<std::span<const std::byte>, 1> sliceLevels{sliceTexels};
    const Device::Image volume = makeTexture(2, 2, sliceLevels, Device::PixelFormat::Rgba8, Device::TextureType::Volume, 4);
    for (int slice = 0; slice < 4; ++slice) {
        EXPECT_TRUE(isNear(sample("volume", volume, sampler, {0.0F, (static_cast<float>(slice) + 0.5F) / 4.0F, 0.0F, 1.0F}).at(0, 0), colors[static_cast<std::size_t>(slice)])) << "Slice " << slice;
    }

    const std::vector<std::byte> faceTexels = fill(colors, 4);
    const std::array<std::span<const std::byte>, 1> faceLevels{faceTexels};
    const Device::Image cube = makeTexture(2, 2, faceLevels, Device::PixelFormat::Rgba8, Device::TextureType::Cube, 6);
    for (int face = 0; face < 6; ++face) {
        EXPECT_TRUE(isNear(sample("cube", cube, sampler, {0.0F, static_cast<float>(face), 0.0F, 1.0F}).at(0, 0), colors[static_cast<std::size_t>(face)])) << "Face " << face;
    }
}

// Each mip level holds its own pixels, which a draw reads by its level, and the levels of detail of a sampler clamp the level it reads.
TEST_P(GpuTextureTest, ReadsEveryMipLevelWithinTheLevelsOfTheSampler) {
    const std::array<math::Color, 3> colors{{{1.0F, 0.0F, 0.0F, 1.0F}, {0.0F, 1.0F, 0.0F, 1.0F}, {0.0F, 0.0F, 1.0F, 1.0F}}};
    const std::vector<std::byte> first = fill(std::span(colors).first(1), 16);
    const std::vector<std::byte> second = fill(std::span(colors).subspan(1, 1), 4);
    const std::vector<std::byte> third = fill(std::span(colors).subspan(2, 1), 1);
    const std::array<std::span<const std::byte>, 3> levels{first, second, third};
    const Device::Image texture = makeTexture(4, 4, levels);

    const Device::Sampler sampler = makeSampler(kNearest);
    for (int level = 0; level < 3; ++level) {
        EXPECT_TRUE(isNear(sample("textured", texture, sampler, {static_cast<float>(level), 0.0F, 0.0F, 1.0F}).at(0, 0), colors[static_cast<std::size_t>(level)])) << "Level " << level;
    }

    const Device::Sampler clamped = makeSampler({.minification = Device::Filter::Nearest, .magnification = Device::Filter::Nearest, .minLod = 1.0F, .maxLod = 1.0F});
    EXPECT_TRUE(isNear(sample("textured", texture, clamped, {0.0F, 0.0F, 0.0F, 1.0F}).at(0, 0), colors[1]));
    EXPECT_TRUE(isNear(sample("textured", texture, clamped, {2.0F, 0.0F, 0.0F, 1.0F}).at(0, 0), colors[1]));
}

// Nearest filtering keeps the texels apart and linear filtering mixes them, and the wraps repeat, mirror or clamp the coordinates past the edge.
TEST_P(GpuTextureTest, FiltersAndWrapsAsTheSamplerSays) {
    const std::array<math::Color, 2> colors{math::Color::black(), math::Color::white()};
    const std::vector<std::byte> texels = fill(colors, 1);
    const std::array<std::span<const std::byte>, 1> levels{texels};
    const Device::Image texture = makeTexture(2, 1, levels);

    const Pixels nearest = sample("textured", texture, makeSampler(kNearest), {0.0F, 0.0F, 0.0F, 1.0F}, 4, 1);
    const Pixels linear = sample("textured", texture, makeSampler({}), {0.0F, 0.0F, 0.0F, 1.0F}, 4, 1);
    EXPECT_TRUE(isNear(nearest.at(1, 0), math::Color::black()));
    EXPECT_TRUE(isNear(nearest.at(2, 0), math::Color::white()));
    EXPECT_TRUE(isNear(linear.at(1, 0), {0.25F, 0.25F, 0.25F, 1.0F}, 3));
    EXPECT_TRUE(isNear(linear.at(2, 0), {0.75F, 0.75F, 0.75F, 1.0F}, 3));

    const std::array<std::pair<Device::Wrap, std::array<math::Color, 2>>, 3> wraps{{
        {Device::Wrap::Repeat, {math::Color::black(), math::Color::white()}},
        {Device::Wrap::MirroredRepeat, {math::Color::white(), math::Color::black()}},
        {Device::Wrap::ClampToEdge, {math::Color::white(), math::Color::white()}},
    }};

    for (const auto& [wrap, expected] : wraps) {
        const Device::Sampler sampler = makeSampler({.minification = Device::Filter::Nearest, .magnification = Device::Filter::Nearest, .wrapU = wrap, .wrapV = wrap});
        const Pixels pixels = sample("textured", texture, sampler, {0.0F, 0.0F, 0.0F, 2.0F}, 8, 1);
        EXPECT_TRUE(isNear(pixels.at(5, 0), expected[0])) << static_cast<int>(wrap);
        EXPECT_TRUE(isNear(pixels.at(6, 0), expected[1])) << static_cast<int>(wrap);
    }

    const Device::Sampler anisotropic = makeSampler({.mipmap = Device::Filter::Linear, .maxAnisotropy = std::min(4, capabilities().maxAnisotropy)});
    EXPECT_TRUE(isNear(sample("textured", texture, anisotropic, {0.0F, 0.0F, 0.0F, 1.0F}, 4, 1).at(0, 0), math::Color::black()));
}

// A pixel that covers 16 texels across and one down reads a sharper level with anisotropic filtering than without it, which reads the level of the longer side.
TEST_P(GpuTextureTest, ReadsSharperLevelsWithAnisotropicFiltering) {
    if (capabilities().maxAnisotropy < 16) {
        GTEST_SKIP() << "The GPU of this device filters with at most " << capabilities().maxAnisotropy << " samples of anisotropy.";
    }

    const Device::Image texture = makeLevelTexture();
    const Device::SamplerDesc linear{.mipmap = Device::Filter::Linear, .wrapU = Device::Wrap::Repeat, .wrapV = Device::Wrap::Repeat};
    Device::SamplerDesc anisotropic = linear;
    anisotropic.maxAnisotropy = 16;
    const std::array<float, 4> lookup{0.0F, 1.0F / 16.0F, 0.0F, 1.0F};
    const Pixels plain = sample("implicit", texture, makeSampler(linear), lookup, 4, 4);
    const Pixels sharp = sample("implicit", texture, makeSampler(anisotropic), lookup, 4, 4);
    EXPECT_GT(plain.at(1, 1).r, 0.4F);
    EXPECT_LT(sharp.at(1, 1).r, plain.at(1, 1).r - 0.2F);
}

// A bias of the level of detail moves a lookup to a smaller level, where the device takes one.
TEST_P(GpuTextureTest, BiasesTheLevelOfDetailOfALookup) {
    if (capabilities().maxLodBias < 2.0F) {
        GTEST_SKIP() << "The samplers of this graphics API take no bias of the level of detail of 2.";
    }

    const Device::Image texture = makeLevelTexture();
    const Device::SamplerDesc unbiased{.mipmap = Device::Filter::Linear, .wrapU = Device::Wrap::Repeat, .wrapV = Device::Wrap::Repeat};
    Device::SamplerDesc biased = unbiased;
    biased.lodBias = 2.0F;
    const std::array<float, 4> lookup{0.0F, 0.25F, 0.0F, 0.25F};
    const Pixels plain = sample("implicit", texture, makeSampler(unbiased), lookup, 4, 4);
    const Pixels moved = sample("implicit", texture, makeSampler(biased), lookup, 4, 4);
    EXPECT_TRUE(isNear(plain.at(1, 1), {64.0F / 255.0F, 0.0F, 0.0F, 1.0F}, 12));
    EXPECT_TRUE(isNear(moved.at(1, 1), {128.0F / 255.0F, 0.0F, 0.0F, 1.0F}, 12));
}

// A sampler that clamps to its border across reads the border color past the right edge of the image, where the device has border colors.
TEST_P(GpuTextureTest, ReadsTheBorderColorOutsideTheImage) {
    if (!capabilities().borderColors) {
        GTEST_SKIP() << "The samplers of this graphics API read no border color.";
    }

    const std::array<math::Color, 2> red{math::Color{1.0F, 0.0F, 0.0F, 1.0F}, math::Color{1.0F, 0.0F, 0.0F, 1.0F}};
    const std::vector<std::byte> texels = fill(red, 1);
    const std::array<std::span<const std::byte>, 1> levels{texels};
    const Device::Image texture = makeTexture(2, 1, levels);
    for (const auto& [border, expected] : std::array<std::pair<Device::BorderColor, math::Color>, 3>{{
             {Device::BorderColor::OpaqueWhite, math::Color::white()},
             {Device::BorderColor::OpaqueBlack, math::Color::black()},
             {Device::BorderColor::TransparentBlack, math::Color::transparent()},
         }}) {
        const Device::Sampler sampler = makeSampler({.minification = Device::Filter::Nearest, .magnification = Device::Filter::Nearest, .wrapU = Device::Wrap::ClampToBorder, .borderColor = border});
        const Pixels pixels = sample("implicit", texture, sampler, {0.0F, 1.0F, 0.0F, 2.0F}, 8, 1);
        EXPECT_TRUE(isNear(pixels.at(1, 0), math::Color{1.0F, 0.0F, 0.0F, 1.0F})) << static_cast<int>(border);
        EXPECT_TRUE(isNear(pixels.at(6, 0), expected)) << static_cast<int>(border);
    }
}

// Each axis of a sampler wraps as it says, so a texture repeats across while it clamps down.
TEST_P(GpuTextureTest, WrapsEachAxisApart) {
    const std::array<math::Color, 4> colors{math::Color::black(), math::Color::white(), math::Color{1.0F, 0.0F, 0.0F, 1.0F}, math::Color{0.0F, 1.0F, 0.0F, 1.0F}};
    std::vector<std::byte> texels;
    for (const math::Color color : colors) {
        const std::array<math::Color, 1> one{color};
        const std::vector<std::byte> texel = fill(one, 1);
        texels.insert(texels.end(), texel.begin(), texel.end());
    }

    const std::array<std::span<const std::byte>, 1> levels{texels};
    const Device::Image texture = makeTexture(2, 2, levels);
    const Device::Sampler sampler = makeSampler({.minification = Device::Filter::Nearest, .magnification = Device::Filter::Nearest, .wrapU = Device::Wrap::Repeat, .wrapV = Device::Wrap::ClampToEdge});
    const Pixels pixels = sample("implicit", texture, sampler, {0.0F, 2.0F, 0.0F, 2.0F}, 8, 8);
    EXPECT_TRUE(isNear(pixels.at(5, 1), math::Color::black()));
    EXPECT_TRUE(isNear(pixels.at(7, 1), math::Color::white()));
    EXPECT_TRUE(isNear(pixels.at(5, 6), math::Color{1.0F, 0.0F, 0.0F, 1.0F}));
    EXPECT_TRUE(isNear(pixels.at(7, 6), math::Color{0.0F, 1.0F, 0.0F, 1.0F}));
}

// A dynamic image takes new pixels every frame, which the draws of that frame sample.
TEST_P(GpuTextureTest, SamplesTheNewPixelsOfDynamicImagesEachFrame) {
    const Device::Image texture = makeImage({.width = 2, .height = 2, .kind = Device::ImageKind::Dynamic, .label = "haylen-test-dynamic"});
    const Device::Sampler sampler = makeSampler(kNearest);
    for (const math::Color color : {math::Color{1.0F, 0.0F, 0.0F, 1.0F}, math::Color{0.0F, 1.0F, 0.0F, 1.0F}, math::Color{0.0F, 0.0F, 1.0F, 1.0F}}) {
        const std::vector<std::byte> texels = fill(std::span(&color, 1), 4);
        const std::array<Device::ImageWrite, 1> writes{{{.image = texture, .region = {0, 0, 2, 2}, .pixels = texels}}};
        device().writeImages(writes);
        EXPECT_TRUE(isNear(sample("textured", texture, sampler, {0.0F, 0.0F, 0.0F, 1.0F}).at(0, 0), color)) << color.toHex();
    }
}

// A write of a region of a dynamic image replaces the pixels of the region and keeps the others, the way a glyph atlas sends only the glyphs it added, and several regions of one image change in one call.
TEST_P(GpuTextureTest, KeepsThePixelsOutsideTheRegionThatAWriteReplaces) {
    const Device::Image texture = makeImage({.width = 4, .height = 1, .kind = Device::ImageKind::Dynamic, .label = "haylen-test-dynamic"});
    const Device::Sampler sampler = makeSampler(kNearest);
    const math::Color red{1.0F, 0.0F, 0.0F, 1.0F};
    const math::Color green{0.0F, 1.0F, 0.0F, 1.0F};
    const std::vector<std::byte> whole = fill(std::span(&red, 1), 4);
    const std::array<Device::ImageWrite, 1> first{{{.image = texture, .region = {0, 0, 4, 1}, .pixels = whole}}};
    device().writeImages(first);
    EXPECT_TRUE(isNear(sample("textured", texture, sampler, {0.0F, 0.0F, 0.0F, 1.0F}, 4, 1).at(3, 0), red));

    const std::vector<std::byte> part = fill(std::span(&green, 1), 2);
    const std::array<Device::ImageWrite, 1> second{{{.image = texture, .region = {2, 0, 2, 1}, .pixels = part}}};
    device().writeImages(second);
    const Pixels pixels = sample("textured", texture, sampler, {0.0F, 0.0F, 0.0F, 1.0F}, 4, 1);
    EXPECT_TRUE(isNear(pixels.at(0, 0), red));
    EXPECT_TRUE(isNear(pixels.at(1, 0), red));
    EXPECT_TRUE(isNear(pixels.at(2, 0), green));
    EXPECT_TRUE(isNear(pixels.at(3, 0), green));

    const math::Color blue{0.0F, 0.0F, 1.0F, 1.0F};
    const std::vector<std::byte> left = fill(std::span(&blue, 1), 1);
    const std::vector<std::byte> right = fill(std::span(&red, 1), 1);
    const std::array<Device::ImageWrite, 2> apart{{{.image = texture, .region = {0, 0, 1, 1}, .pixels = left}, {.image = texture, .region = {3, 0, 1, 1}, .pixels = right}}};
    device().writeImages(apart);
    const Pixels both = sample("textured", texture, sampler, {0.0F, 0.0F, 0.0F, 1.0F}, 4, 1);
    EXPECT_TRUE(isNear(both.at(0, 0), blue));
    EXPECT_TRUE(isNear(both.at(1, 0), red));
    EXPECT_TRUE(isNear(both.at(2, 0), green));
    EXPECT_TRUE(isNear(both.at(3, 0), red));
}

// Each call that changes a texture reaches that texture alone, also after a draw that read it through the first slot and another texture through a later one, which leaves the later one the last that the graphics API bound.
TEST_P(GpuTextureTest, ChangesOnlyTheTextureItNamesAfterADrawWithTwo) {
    struct Edit {
        std::string_view call;
        Device::PixelFormat format = Device::PixelFormat::Rgba8;
        int level = 0;
        math::Color expected;
        std::function<void(Device::Image)> run;
    };

    // The first levels of the two textures are green and blue, and their second levels black.
    const std::array<math::Color, 3> colors{math::Color{0.0F, 1.0F, 0.0F, 1.0F}, math::Color{0.0F, 0.0F, 1.0F, 1.0F}, math::Color::black()};
    const Device::Sampler sampler = makeSampler(kNearest);
    // clang-format off
    const auto paint = [&](Device::Image image) {
        const math::Color white = math::Color::white();
        const std::vector<std::byte> texels = fill(std::span(&white, 1), 64);
        const std::array<Device::ImageWrite, 1> writes{{{.image = image, .region = {0, 0, 8, 8}, .pixels = texels}}};
        device().writeImages(writes);
    };
    std::vector<Edit> edits{
        {.call = "writeImages", .expected = math::Color::white(), .run = paint},
        {.call = "generateMipmaps", .level = 1, .expected = colors[0], .run = [&](Device::Image image) { device().generateMipmaps(image); }},
    };
    // clang-format on
    const auto isCopied = [&](std::size_t index) { return capabilities().getFormat(static_cast<Device::PixelFormat>(index)).blockCopies && ImageInfo::getBlock(static_cast<Device::PixelFormat>(index)).width == 4; };
    const auto formats = std::views::iota(std::size_t{0}, Device::kPixelFormatCount);
    const auto copied = std::ranges::find_if(formats, isCopied);
    Device::Buffer blocks;
    if (copied != formats.end()) {
        const auto format = static_cast<Device::PixelFormat>(*copied);
        const test::CompressedBlocks::Block block = test::CompressedBlocks::make(format);
        // The images start with blocks of zeros, which lie behind the blocks that the edit copies.
        std::vector<std::byte> bytes = makeBlockRows(format, block.bytes, 8, 8);
        bytes.resize(bytes.size() * 2);
        blocks = device().makeBuffer({.data = bytes, .usage = {.storage = true, .copySource = true}, .label = "haylen-test-blocks"});
        edits.push_back({.call = "copyBlocks", .format = format, .expected = block.sampled, .run = [&](Device::Image image) { device().copyBlocks(blocks, 0, image, 0, 0); }});
    }

    for (const Edit& edit : edits) {
        std::array<Device::Image, 2> textures{};
        std::ranges::generate(textures, [&] { return makeImage({.width = 8, .height = 8, .mipLevels = 2, .format = edit.format, .kind = Device::ImageKind::Dynamic, .label = "haylen-test-paired"}); });
        if (edit.format == Device::PixelFormat::Rgba8) {
            const std::vector<std::byte> texels = fill(colors, 64);
            const std::span<const std::byte> all(texels);
            const std::array<Device::ImageWrite, 4> writes{{
                {.image = textures[0], .region = {0, 0, 8, 8}, .pixels = all.first(256)},
                {.image = textures[1], .region = {0, 0, 8, 8}, .pixels = all.subspan(256, 256)},
                {.image = textures[0], .mipLevel = 1, .region = {0, 0, 4, 4}, .pixels = all.last(64)},
                {.image = textures[1], .mipLevel = 1, .region = {0, 0, 4, 4}, .pixels = all.last(64)},
            }};
            device().writeImages(writes);
        } else {
            std::ranges::for_each(textures, [&](Device::Image image) { device().copyBlocks(blocks, 3 * kBlockLevelBytes, image, 0, 0); });
        }

        const std::array<float, 4> lookup{static_cast<float>(edit.level), 0.0F, 0.0F, 1.0F};
        const Pixels before = sampleAll("paired", textures, sampler, lookup, 1, 2);
        edit.run(textures[0]);
        const Pixels after = sampleAll("paired", textures, sampler, lookup, 1, 2);
        EXPECT_TRUE(isNear(after.at(0, 0), edit.expected, 3)) << edit.call << " did not reach its texture.";
        EXPECT_EQ(after.at(0, 1).toHex(), before.at(0, 1).toHex()) << edit.call << " changed another texture.";
    }

    device().destroy(blocks);
}

// Each cube of a cube array reads the face that a draw asks for, on a device with cube arrays, and a device without them refuses one.
TEST_P(GpuTextureTest, SamplesTheFacesOfEachCubeOfACubeArray) {
    if (!capabilities().cubeArrays) {
        EXPECT_EQ(test::ContractRule::of([&] { static_cast<void>(device().makeImage({.type = Device::TextureType::CubeArray, .width = 2, .height = 2, .layers = 6, .kind = Device::ImageKind::RenderTarget})); }), gpu::ContractError::Rule::Image);
        GTEST_SKIP() << "The device has no cube arrays, which OpenGL ES before 3.2 and WebGL2 lack.";
    }

    const std::vector<math::Color> colors = makeLayerColors(12);
    const std::vector<std::byte> texels = fill(colors, 4);
    const std::array<std::span<const std::byte>, 1> levels{texels};
    const Device::Image cubes = makeTexture(2, 2, levels, Device::PixelFormat::Rgba8, Device::TextureType::CubeArray, 12);
    const Device::Sampler sampler = makeSampler(kNearest);
    for (int layer = 0; layer < 12; ++layer) {
        const std::array<float, 4> lookup{0.0F, static_cast<float>(layer % 6), static_cast<float>(layer / 6), 1.0F};
        EXPECT_TRUE(isNear(sample("cube_array", cubes, sampler, lookup).at(0, 0), colors[static_cast<std::size_t>(layer)])) << "Layer " << layer;
    }
}

// A view samples only its range of mip levels and layers, as an image of its own type: the levels of a flat image from its first one, faces of a cube as the layers of an array, and the slices of a volume from a smaller level.
TEST_P(GpuTextureTest, SamplesTheMipLevelsAndLayersOfAView) {
    if (!capabilities().imageViews) {
        GTEST_SKIP() << "The device has no views of images, which OpenGL ES without a texture view extension and WebGL2 lack.";
    }

    const Device::Sampler sampler = makeSampler(kNearest);
    const Device::Image levels = makeLevelTexture();
    const Device::Image smaller = makeView({.image = levels, .baseMipLevel = 2, .mipLevels = 3});
    for (int level = 0; level < 3; ++level) {
        const math::Color expected{static_cast<float>((level + 2) * 32) / 255.0F, 0.0F, 0.0F, 1.0F};
        EXPECT_TRUE(isNear(sample("textured", smaller, sampler, {static_cast<float>(level), 0.0F, 0.0F, 1.0F}).at(0, 0), expected)) << "Level " << level;
    }

    const std::vector<math::Color> colors = makeLayerColors(6);
    const std::vector<std::byte> faceTexels = fill(colors, 4);
    const std::array<std::span<const std::byte>, 1> faceLevels{faceTexels};
    const Device::Image cube = makeTexture(2, 2, faceLevels, Device::PixelFormat::Rgba8, Device::TextureType::Cube, 6);
    const Device::Image faces = makeView({.image = cube, .type = Device::TextureType::Array, .baseLayer = 2, .layers = 3});
    for (int layer = 0; layer < 3; ++layer) {
        EXPECT_TRUE(isNear(sample("array", faces, sampler, {0.0F, static_cast<float>(layer), 0.0F, 1.0F}).at(0, 0), colors[static_cast<std::size_t>(layer + 2)])) << "Layer " << layer;
    }

    const std::vector<std::byte> firstSlices = fill(std::span(colors).first(4), 4);
    const std::vector<std::byte> secondSlices = fill(std::span(colors).subspan(4, 2), 1);
    const std::array<std::span<const std::byte>, 2> sliceLevels{firstSlices, secondSlices};
    const Device::Image volume = makeTexture(2, 2, sliceLevels, Device::PixelFormat::Rgba8, Device::TextureType::Volume, 4);
    const Device::Image smallVolume = makeView({.image = volume, .type = Device::TextureType::Volume, .baseMipLevel = 1, .layers = 4});
    for (int slice = 0; slice < 2; ++slice) {
        const std::array<float, 4> lookup{0.0F, (static_cast<float>(slice) + 0.5F) / 2.0F, 0.0F, 1.0F};
        EXPECT_TRUE(isNear(sample("volume", smallVolume, sampler, lookup).at(0, 0), colors[static_cast<std::size_t>(slice + 4)])) << "Slice " << slice;
    }

    if (!capabilities().cubeArrays) {
        return;
    }

    const std::vector<math::Color> cubeColors = makeLayerColors(12);
    const std::vector<std::byte> cubeTexels = fill(cubeColors, 4);
    const std::array<std::span<const std::byte>, 1> cubeLevels{cubeTexels};
    const Device::Image cubes = makeTexture(2, 2, cubeLevels, Device::PixelFormat::Rgba8, Device::TextureType::CubeArray, 12);
    const Device::Image second = makeView({.image = cubes, .type = Device::TextureType::CubeArray, .baseLayer = 6, .layers = 6});
    for (int face = 0; face < 6; ++face) {
        EXPECT_TRUE(isNear(sample("cube_array", second, sampler, {0.0F, static_cast<float>(face), 0.0F, 1.0F}).at(0, 0), cubeColors[static_cast<std::size_t>(face + 6)])) << "Face " << face;
    }
}

// A dynamic image takes new pixels for each mip level and layer, which a draw reads at that level and layer, and each slice of each level of a volume.
TEST_P(GpuTextureTest, WritesEveryMipLevelAndLayerOfADynamicImage) {
    const Device::Sampler sampler = makeSampler(kNearest);
    const std::vector<math::Color> colors = makeLayerColors(6);
    const Device::Image layers = makeImage({.type = Device::TextureType::Array, .width = 4, .height = 4, .layers = 2, .mipLevels = 3, .kind = Device::ImageKind::Dynamic, .label = "haylen-test-dynamic-layers"});
    std::vector<std::vector<std::byte>> texels;
    std::vector<Device::ImageWrite> writes;
    for (int level = 0; level < 3; ++level) {
        for (int layer = 0; layer < 2; ++layer) {
            const int side = 4 >> level;
            texels.push_back(fill(std::span(colors).subspan(static_cast<std::size_t>((level * 2) + layer), 1), side * side));
        }
    }

    for (int level = 0; level < 3; ++level) {
        for (int layer = 0; layer < 2; ++layer) {
            const int side = 4 >> level;
            writes.push_back({.image = layers, .mipLevel = level, .layer = layer, .region = {0, 0, side, side}, .pixels = texels[static_cast<std::size_t>((level * 2) + layer)]});
        }
    }

    device().writeImages(writes);
    for (int level = 0; level < 3; ++level) {
        for (int layer = 0; layer < 2; ++layer) {
            const std::array<float, 4> lookup{static_cast<float>(level), static_cast<float>(layer), 0.0F, 1.0F};
            EXPECT_TRUE(isNear(sample("array", layers, sampler, lookup).at(0, 0), colors[static_cast<std::size_t>((level * 2) + layer)])) << "Level " << level << ", layer " << layer;
        }
    }

    const Device::Image volume = makeImage({.type = Device::TextureType::Volume, .width = 2, .height = 2, .layers = 2, .mipLevels = 2, .kind = Device::ImageKind::Dynamic, .label = "haylen-test-dynamic-volume"});
    const std::vector<std::byte> first = fill(std::span(colors).first(1), 4);
    const std::vector<std::byte> second = fill(std::span(colors).subspan(1, 1), 4);
    const std::vector<std::byte> top = fill(std::span(colors).subspan(2, 1), 1);
    const std::array<Device::ImageWrite, 3> slices{{
        {.image = volume, .layer = 0, .region = {0, 0, 2, 2}, .pixels = first},
        {.image = volume, .layer = 1, .region = {0, 0, 2, 2}, .pixels = second},
        {.image = volume, .mipLevel = 1, .region = {0, 0, 1, 1}, .pixels = top},
    }};
    device().writeImages(slices);
    EXPECT_TRUE(isNear(sample("volume", volume, sampler, {0.0F, 0.25F, 0.0F, 1.0F}).at(0, 0), colors[0]));
    EXPECT_TRUE(isNear(sample("volume", volume, sampler, {0.0F, 0.75F, 0.0F, 1.0F}).at(0, 0), colors[1]));
    EXPECT_TRUE(isNear(sample("volume", volume, sampler, {1.0F, 0.5F, 0.0F, 1.0F}).at(0, 0), colors[2]));
}

// Every smaller mip level that the GPU generates is the box filter of the level above it, within the rounding of its texels, for each layer of an array, each face of a cube and the slices of a volume.
TEST_P(GpuTextureTest, GeneratesEveryMipLevelAsTheBoxFilterOfTheLevelAboveIt) {
    ASSERT_TRUE(capabilities().getFormat(Device::PixelFormat::Rgba8).mipmaps);
    const Device::Sampler sampler = makeSampler(kNearest);
    for (const Device::TextureType type : {Device::TextureType::Flat, Device::TextureType::Array, Device::TextureType::Cube, Device::TextureType::Volume}) {
        const int layers = type == Device::TextureType::Flat ? 1 : (type == Device::TextureType::Array ? 2 : (type == Device::TextureType::Cube ? 6 : 4));
        const Device::Image image = makeImage({.type = type, .width = 8, .height = 8, .layers = layers, .mipLevels = 4, .kind = Device::ImageKind::Dynamic, .label = "haylen-test-mipmaps"});
        std::vector<std::vector<std::byte>> texels;
        for (int layer = 0; layer < layers; ++layer) {
            texels.push_back(makePattern(8, 8, layer));
        }

        std::vector<Device::ImageWrite> writes;
        for (int layer = 0; layer < layers; ++layer) {
            writes.push_back({.image = image, .layer = layer, .region = {0, 0, 8, 8}, .pixels = texels[static_cast<std::size_t>(layer)]});
        }

        device().writeImages(writes);
        device().generateMipmaps(image);
        for (int level = 1; level < 4; ++level) {
            expectBoxFiltered(image, type, sampler, level, layers);
        }
    }
}

// A render target generates its mip levels from what a pass drew into its first level, which the passes after it sample.
TEST_P(GpuTextureTest, GeneratesTheMipLevelsOfARenderTarget) {
    const math::Color color{0.2F, 0.6F, 0.8F, 1.0F};
    const Device::Image target = makeImage({.width = 8, .height = 8, .mipLevels = 4, .kind = Device::ImageKind::RenderTarget, .label = "haylen-test-mipmapped-target"});
    const std::array<Device::ColorAttachment, 1> colors{{{.image = target, .clear = color}}};
    device().beginPass({.colors = colors});
    device().endPass();
    device().generateMipmaps(target);
    const Device::Sampler sampler = makeSampler(kNearest);
    EXPECT_TRUE(isNear(sample("textured", target, sampler, {3.0F, 0.0F, 0.0F, 1.0F}).at(0, 0), color));
    EXPECT_EQ(test::ContractRule::of([&] { device().generateMipmaps(makeLevelTexture()); }), gpu::ContractError::Rule::Mipmaps);
}

// A pass draws depth into one layer of an array of depths, as one cascade of a shadow map, and the other layers keep their own depth.
TEST_P(GpuTextureTest, DrawsDepthIntoOneLayerOfAnArray) {
    const Device::PixelFormat format = Device::PixelFormat::Depth32Float;
    if (!capabilities().getFormat(format).sample) {
        GTEST_SKIP() << "The device samples no image of 32-bit float depth.";
    }

    if (!capabilities().depthLayers) {
        GTEST_SKIP() << "The driver of the device lands the depth drawn into a later layer in another layer, as the table of driver issues lists, so the device draws depth only into the first layer.";
    }

    const Device::Image cascades = makeImage({.type = Device::TextureType::Array, .width = 8, .height = 8, .layers = 3, .format = format, .kind = Device::ImageKind::DepthStencil, .label = "haylen-test-cascades"});
    const Device::Pipeline writing = device().makePipeline({.program = program("depth"), .depthStencil = {.format = format, .depthCompare = Device::CompareFunction::Always, .depthWrite = true}, .label = "haylen-test-depth-only"});
    for (int layer = 0; layer < 3; ++layer) {
        device().beginPass({.depthStencil = Device::DepthStencilAttachment{.image = cascades, .layer = layer, .depthStore = Device::Store::Store, .clearDepth = 1.0F}});
        if (layer == 1) {
            device().applyPipeline(writing);
            drawPlane(math::Color::white(), 0.0F);
        }

        device().endPass();
    }

    // The plane lies at the depth 0 or 0.5 of the API, in front of the reference, and the cleared layers stay behind it.
    const Device::Sampler sampler = makeSampler({.minification = Device::Filter::Nearest, .magnification = Device::Filter::Nearest, .compare = Device::CompareFunction::LessEqual});
    for (int layer = 0; layer < 3; ++layer) {
        const math::Color expected = layer == 1 ? math::Color::black() : math::Color::white();
        EXPECT_TRUE(isNear(sample("shadow_layers", cascades, sampler, {0.0F, static_cast<float>(layer), 0.75F, 1.0F}).at(0, 0), expected)) << "Layer " << layer;
    }

    device().destroy(writing);
}

// A multisampled pass resolves into a mip level and a layer of an array, which a draw then reads there.
TEST_P(GpuTextureTest, ResolvesIntoAMipLevelAndALayer) {
    if ((capabilities().getFormat(Device::PixelFormat::Rgba8).sampleCounts & 4U) == 0) {
        GTEST_SKIP() << "The device draws no image of four samples.";
    }

    const math::Color color{0.8F, 0.2F, 0.4F, 1.0F};
    const Device::Image samples = makeTarget(4, 4, Device::PixelFormat::Rgba8, 4);
    const Device::Image layers = makeImage({.type = Device::TextureType::Array, .width = 8, .height = 8, .layers = 2, .mipLevels = 2, .kind = Device::ImageKind::RenderTarget, .label = "haylen-test-resolved-layers"});
    const std::array<Device::ColorAttachment, 1> colors{{{.image = samples, .store = Device::Store::Discard, .clear = color, .resolve = layers, .resolveMipLevel = 1, .resolveLayer = 1}}};
    device().beginPass({.colors = colors});
    device().endPass();
    const Device::Sampler sampler = makeSampler(kNearest);
    EXPECT_TRUE(isNear(sample("array", layers, sampler, {1.0F, 1.0F, 0.0F, 1.0F}).at(0, 0), color));
}

// A pass draws into one mip level of an image while its draws sample a view of the level above it, as a chain of bloom or a pyramid of depth needs.
TEST_P(GpuTextureTest, SamplesTheLevelAboveTheLevelThatAPassDrawsInto) {
    if (!capabilities().imageViews) {
        GTEST_SKIP() << "The device has no views of images, which OpenGL ES without a texture view extension and WebGL2 lack.";
    }

    const math::Color color{0.4F, 0.8F, 0.2F, 1.0F};
    const Device::Image chain = makeImage({.width = 4, .height = 4, .mipLevels = 2, .kind = Device::ImageKind::RenderTarget, .label = "haylen-test-chain"});
    const std::array<Device::ColorAttachment, 1> first{{{.image = chain, .clear = color}}};
    device().beginPass({.colors = first});
    device().endPass();

    const Device::Image above = makeView({.image = chain});
    const Device::Sampler sampler = makeSampler(kNearest);
    const std::array<Device::ColorTarget, 1> formats{};
    const Device::Pipeline pipeline = device().makePipeline({.program = program("textured"), .colors = formats, .label = "haylen-test-chain"});
    const std::array<Device::ColorAttachment, 1> second{{{.image = chain, .mipLevel = 1, .clear = math::Color::black()}}};
    const std::array<float, 4> lookup{0.0F, 0.0F, 0.0F, 1.0F};
    device().beginPass({.colors = second});
    device().applyPipeline(pipeline);
    Device::Bindings bindings;
    bindings.textures[0] = above;
    bindings.samplers[0] = sampler;
    device().applyBindings(bindings);
    device().applyUniforms(0, std::as_bytes(std::span(lookup)));
    device().draw(0, 3, 1);
    device().endPass();
    device().destroy(pipeline);
    EXPECT_TRUE(isNear(sample("textured", chain, sampler, {1.0F, 0.0F, 0.0F, 1.0F}).at(0, 0), color));
}

// Every kind of buffer of the platform that the device imports reads back the color of its pixels without a copy at the slot of a stream frame, and the device lets go of the buffer once the GPU no longer reads it. The `VideoFrame` of a browser belongs to the engine side of a page, which the program of these tests has none of, so the camera of the demo plugin of the test project shows those.
TEST_P(GpuTextureTest, SamplesFramesOfEveryBufferThatTheDeviceImports) {
    constexpr std::array<FrameKind, 5> kinds{FrameKind::PixelBuffer, FrameKind::IoSurface, FrameKind::HardwareBuffer, FrameKind::SharedHandle, FrameKind::DmaBuf};
    if (std::ranges::none_of(kinds, [this](FrameKind kind) { return capabilities().hasFrameImport(kind); })) {
        GTEST_SKIP() << "The graphics API of this device imports no buffer that a program makes without a page.";
    }

    const Device::Sampler sampler = makeSampler(kNearest);
    for (const FrameKind kind : kinds) {
        if (!capabilities().hasFrameImport(kind)) {
            continue;
        }

        test::PlatformBuffer buffer(device(), kind, 4, 4, kColor);
        const Device::Image image = device().importFrame(buffer.makeFrame());
        const Pixels pixels = sample("frame", image, sampler, {0.0F, 0.0F, 0.0F, 1.0F});
        EXPECT_TRUE(isNear(pixels.at(0, 0), kColor, 3)) << static_cast<int>(kind);
        EXPECT_EQ(buffer.getReleases(), 0) << "The device holds the buffer while the image lives.";

        // The first read finishes the frame that ended the image on the GPU, and the next frame runs its release.
        device().destroy(image);
        static_cast<void>(clearAndRead(math::Color::black(), 1, 1));
        static_cast<void>(clearAndRead(math::Color::black(), 1, 1));
        EXPECT_EQ(buffer.getReleases(), 1) << static_cast<int>(kind);
    }
}

INSTANTIATE_TEST_SUITE_P(Devices, GpuTextureTest, ::testing::ValuesIn(test::GpuFixture::getTestedApis()), test::GpuFixture::nameApi);
GTEST_ALLOW_UNINSTANTIATED_PARAMETERIZED_TEST(GpuTextureTest);

} // namespace haylen::gpu
