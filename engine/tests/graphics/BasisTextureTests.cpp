#include <gtest/gtest.h>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <initializer_list>
#include <stdexcept>
#include <string>
#include <vector>

#include "graphics/BasisTexture.hpp"
#include "graphics/KtxTexture.hpp"
#include "haylen/graphics/Image.hpp"
#include "haylen/graphics/ImageDecoders.hpp"
#include "haylen/graphics/TextureImage.hpp"
#include "math/HalfFloat.hpp"
#include "support/TestFiles.hpp"
#include "support/TestPaths.hpp"

namespace haylen::graphics {

// Transcodes the KTX2 files of Basis Universal of the test data, which its encoder made from images of flat colors made for the tests: 8 by 8 pixels of red on the left and blue on the right in ETC1S with mipmaps, of opaque white over transparent black in UASTC, a cube of 4 by 4 pixels with one color on each face, and 8 by 8 pixels of the linear light 4 on the left and 0.5 on the right in UASTC HDR 4x4 and in UASTC HDR 6x6.
class BasisTextureTest : public ::testing::Test {
  protected:
    using Format = gpu::Device::PixelFormat;

    [[nodiscard]] static std::vector<std::uint8_t> file(const std::string& name) {
        return test::TestFiles::read(test::TestPaths::getData() / "images" / name);
    }

    // A device that samples exactly the formats.
    [[nodiscard]] static gpu::Device::Capabilities sampling(std::initializer_list<Format> formats) {
        gpu::Device::Capabilities device;
        for (const Format format : formats) {
            device.getFormat(format).sample = true;
        }

        return device;
    }

    // The channel of a pixel of the first level of a texture of RGBA8 that is the given number of pixels wide.
    [[nodiscard]] static int byteAt(const KtxTexture& texture, int x, int y, int channel) {
        const auto index = static_cast<std::size_t>((y * texture.width + x) * 4 + channel);
        return static_cast<int>(texture.levels.front()[index]);
    }

    // The channel of a pixel of the first level of a texture of half floats.
    [[nodiscard]] static float lightAt(const KtxTexture& texture, int x, int y, int channel) {
        const auto index = static_cast<std::size_t>((y * texture.width + x) * 8 + channel * 2);
        const auto low = static_cast<std::uint16_t>(texture.levels.front()[index]);
        const auto high = static_cast<std::uint16_t>(texture.levels.front()[index + 1]);
        return math::HalfFloat::toFloat(static_cast<std::uint16_t>(low | (high << 8U)));
    }

    // The sentence of the failure of a read, or an empty text when the file reads.
    [[nodiscard]] static std::string refusal(const std::vector<std::uint8_t>& bytes) {
        try {
            static_cast<void>(KtxTexture::read(bytes, Image::kMaxSide, {}, "textures/crate.ktx2"));
        } catch (const std::runtime_error& error) {
            return error.what();
        }

        return {};
    }

    static void put(std::vector<std::uint8_t>& bytes, std::size_t offset, std::uint64_t value) {
        for (std::size_t index = 0; index < sizeof(value); ++index) {
            bytes.at(offset + index) = static_cast<std::uint8_t>(value >> (8U * index));
        }
    }

    // The places of the header of a KTX2 file and of the first entry of its level index.
    static constexpr std::size_t kSupercompression = 44;
    static constexpr std::size_t kGlobalDataOffset = 64;
    static constexpr std::size_t kGlobalDataLength = 72;
    static constexpr std::size_t kLevelOffset = 80;
    static constexpr std::size_t kLevelUnpackedLength = 96;
};

// Each kind of texture takes the best format that the device samples, in the order of quality, and the uncompressed format only where the device samples none of the compressed ones.
TEST_F(BasisTextureTest, ChoosesTheBestFormatThatTheDeviceSamples) {
    using Kind = BasisTexture::Kind;
    EXPECT_EQ(BasisTexture::choose(sampling({Format::Astc4x4Srgb, Format::Bc7Srgb, Format::Etc2Rgb8Srgb}), Kind::Opaque, true).format, Format::Astc4x4Srgb);
    EXPECT_EQ(BasisTexture::choose(sampling({Format::Bc7, Format::Bc1, Format::Etc2Rgb8}), Kind::Opaque, false).format, Format::Bc7);
    EXPECT_EQ(BasisTexture::choose(sampling({Format::Etc2Rgb8Srgb, Format::Bc1Srgb}), Kind::Opaque, true).format, Format::Etc2Rgb8Srgb);
    EXPECT_EQ(BasisTexture::choose(sampling({Format::Bc1, Format::Bc3}), Kind::Opaque, false).format, Format::Bc1);
    EXPECT_EQ(BasisTexture::choose(sampling({Format::Bc1, Format::Bc3}), Kind::Alpha, false).format, Format::Bc3);
    EXPECT_EQ(BasisTexture::choose(sampling({Format::Etc2Rgb8, Format::Etc2Rgba8}), Kind::Alpha, false).format, Format::Etc2Rgba8);

    const BasisTexture::Target plain = BasisTexture::choose(sampling({Format::Bc1Srgb}), Kind::Alpha, true);
    EXPECT_EQ(plain.format, Format::Rgba8Srgb);
    EXPECT_FALSE(plain.compressed);

    EXPECT_EQ(BasisTexture::choose(sampling({Format::Astc4x4Hdr, Format::Bc6hUfloat}), Kind::Hdr4x4, false).format, Format::Astc4x4Hdr);
    EXPECT_EQ(BasisTexture::choose(sampling({Format::Astc4x4Hdr, Format::Bc6hUfloat}), Kind::Hdr6x6, false).format, Format::Bc6hUfloat);
    EXPECT_EQ(BasisTexture::choose(sampling({Format::Astc6x6Hdr}), Kind::Hdr6x6, false).format, Format::Astc6x6Hdr);
    EXPECT_EQ(BasisTexture::choose(sampling({}), Kind::Hdr4x4, false).format, Format::Rgba16Float);
}

// A texture of ETC1S reaches a device that samples no compressed format as the pixels of its image, with every mip level that the file holds and the color space of sRGB that it names.
TEST_F(BasisTextureTest, TranscodesAnOpaqueTextureWithItsMipmapsToItsPixels) {
    const TextureImage image = TextureImage::decode(file("basis-opaque-etc1s.ktx2"), {}, sampling({}), ImageDecoders{}, "textures/crate.ktx2");
    ASSERT_EQ(image.getFormat(), Format::Rgba8);
    EXPECT_EQ(image.getColorSpace(), Texture::ColorSpace::Srgb);
    EXPECT_EQ(image.getWidth(), 8);
    ASSERT_EQ(image.getFileLevels().size(), 4U);
    EXPECT_EQ(image.getFileLevels()[0].size(), 8U * 8U * 4U);
    EXPECT_EQ(image.getFileLevels()[3].size(), 4U);

    const KtxTexture texture = KtxTexture::read(file("basis-opaque-etc1s.ktx2"), Image::kMaxSide, sampling({}));
    for (const auto& [x, red, blue] : std::array<std::array<int, 3>, 2>{{{0, 220, 40}, {7, 40, 220}}}) {
        EXPECT_NEAR(byteAt(texture, x, 3, 0), red, 8);
        EXPECT_NEAR(byteAt(texture, x, 3, 2), blue, 8);
        EXPECT_EQ(byteAt(texture, x, 3, 3), 255);
    }
}

// A device that samples a compressed format takes the blocks of that format, a block of 4 by 4 pixels for each level that is smaller than a block.
TEST_F(BasisTextureTest, TranscodesToTheCompressedFormatThatTheDeviceSamples) {
    const KtxTexture bc7 = KtxTexture::read(file("basis-opaque-etc1s.ktx2"), Image::kMaxSide, sampling({Format::Bc7Srgb, Format::Bc1Srgb}));
    EXPECT_EQ(bc7.format, Format::Bc7Srgb);
    ASSERT_EQ(bc7.levels.size(), 4U);
    EXPECT_EQ(bc7.levels[0].size(), 4U * 16U);
    EXPECT_EQ(bc7.levels[3].size(), 16U);

    const KtxTexture etc2 = KtxTexture::read(file("basis-alpha-uastc.ktx2"), Image::kMaxSide, sampling({Format::Etc2Rgb8Srgb, Format::Etc2Rgba8Srgb, Format::Etc2Rgb8, Format::Etc2Rgba8}));
    EXPECT_EQ(etc2.format, Format::Etc2Rgba8Srgb);
    EXPECT_EQ(etc2.levels.front().size(), 4U * 16U);
}

// A texture of UASTC keeps its alpha in a format that holds alpha.
TEST_F(BasisTextureTest, KeepsTheAlphaOfATextureOfUastc) {
    const KtxTexture texture = KtxTexture::read(file("basis-alpha-uastc.ktx2"), Image::kMaxSide, sampling({Format::Bc1Srgb}));
    ASSERT_EQ(texture.format, Format::Rgba8Srgb);
    EXPECT_EQ(byteAt(texture, 2, 1, 0), 255);
    EXPECT_EQ(byteAt(texture, 2, 1, 3), 255);
    EXPECT_EQ(byteAt(texture, 2, 6, 3), 0);
}

// Every face of a cube lands at its place in the level, one after the other.
TEST_F(BasisTextureTest, TranscodesEveryFaceOfACube) {
    const KtxTexture texture = KtxTexture::read(file("basis-cube-etc1s.ktx2"), Image::kMaxSide, sampling({}));
    EXPECT_EQ(texture.type, gpu::Device::TextureType::Cube);
    ASSERT_EQ(texture.layers, 6);
    ASSERT_EQ(texture.levels.front().size(), 6U * 4U * 4U * 4U);

    const std::array<std::array<int, 3>, 6> colors{{{255, 0, 0}, {0, 255, 0}, {0, 0, 255}, {255, 255, 0}, {0, 255, 255}, {255, 0, 255}}};
    for (std::size_t face = 0; face < colors.size(); ++face) {
        for (std::size_t channel = 0; channel < 3; ++channel) {
            const std::size_t index = face * 4U * 4U * 4U + 5U * 4U + channel;
            EXPECT_NEAR(static_cast<int>(texture.levels.front()[index]), colors[face][channel], 8) << "Face " << face << ", channel " << channel << ".";
        }
    }
}

// A file of ASTC HDR that the device samples stays as it is, and on a device that does not sample it, like a file of UASTC HDR 6x6, it transcodes to BC6H or to half floats of its linear light.
TEST_F(BasisTextureTest, TranscodesTheLightOfATextureOfHighDynamicRange) {
    EXPECT_EQ(KtxTexture::read(file("basis-light-hdr4x4.ktx2"), Image::kMaxSide, sampling({Format::Astc4x4Hdr})).format, Format::Astc4x4Hdr);
    EXPECT_EQ(KtxTexture::read(file("basis-light-hdr4x4.ktx2"), Image::kMaxSide, sampling({Format::Bc6hUfloat})).format, Format::Bc6hUfloat);
    EXPECT_EQ(KtxTexture::read(file("basis-light-hdr6x6.ktx2"), Image::kMaxSide, sampling({Format::Astc6x6Hdr})).format, Format::Astc6x6Hdr);

    for (const char* name : {"basis-light-hdr4x4.ktx2", "basis-light-hdr6x6.ktx2"}) {
        const KtxTexture texture = KtxTexture::read(file(name), Image::kMaxSide, sampling({}));
        ASSERT_EQ(texture.format, Format::Rgba16Float) << name;
        EXPECT_EQ(texture.colorSpace, Texture::ColorSpace::Linear) << name;
        EXPECT_NEAR(lightAt(texture, 1, 2, 0), 4.0F, 0.2F) << name;
        EXPECT_NEAR(lightAt(texture, 6, 2, 1), 0.5F, 0.05F) << name;
    }
}

// A file that the transcoder cannot read, or of a format of Basis Universal that Haylen does not transcode, fails with a sentence that names it.
TEST_F(BasisTextureTest, RefusesADamagedFileAndAFormatItDoesNotTranscode) {
    std::vector<std::uint8_t> cut = file("basis-opaque-etc1s.ktx2");
    cut.resize(cut.size() - 40);
    EXPECT_EQ(refusal(cut), "The texture \"textures/crate.ktx2\" is damaged, or it holds what Basis Universal does not transcode.");

    // The header says that the levels are not supercompressed, while the level index gives them another size once they are read.
    std::vector<std::uint8_t> lying = file("basis-alpha-uastc.ktx2");
    lying.at(kSupercompression) = 0;
    EXPECT_EQ(refusal(lying), "The texture \"textures/crate.ktx2\" is damaged, or it holds what Basis Universal does not transcode.");
    EXPECT_EQ(refusal(file("basis-opaque-xuastc.ktx2")), "The texture \"textures/crate.ktx2\" holds a format of Basis Universal that Haylen does not transcode. Encode it in ETC1S, UASTC, UASTC HDR 4x4, ASTC HDR 6x6 or UASTC HDR 6x6.");
}

// A file decides nothing that the transcoder asserts on, so a hostile one fails with the sentence of a damaged file in every build.
TEST_F(BasisTextureTest, RefusesAHostileFileInsteadOfEndingTheApp) {
    const std::string damaged = "The texture \"textures/crate.ktx2\" is damaged, or it holds what Basis Universal does not transcode.";

    // The blocks follow the six bytes of the size of the image: one of a single color, in 48 bits, and a run of blocks whose length never ends.
    std::vector<std::uint8_t> endless = file("basis-light-hdr6x6.ktx2");
    const std::size_t blocks = static_cast<std::size_t>(endless.at(kLevelOffset)) + 6;
    ASSERT_GT(endless.size(), blocks + 16);
    std::fill(endless.begin() + static_cast<std::ptrdiff_t>(blocks), endless.end(), std::uint8_t{0xFF});
    put(endless, blocks, 0xFFF8'0000'0000'0004);
    EXPECT_EQ(refusal(endless), damaged);

    // The scheme of UASTC HDR 6x6 declares no size unpacked, which the levels of UASTC need, and its table of slices reads the length of the level.
    std::vector<std::uint8_t> borrowed = file("basis-alpha-uastc.ktx2");
    borrowed.at(kSupercompression) = 4;
    put(borrowed, kGlobalDataOffset, kLevelOffset + 4);
    put(borrowed, kGlobalDataLength, 12);
    put(borrowed, kLevelUnpackedLength, 0);
    EXPECT_EQ(refusal(borrowed), damaged);

    // The global data starts where the file ends.
    std::vector<std::uint8_t> empty = file("basis-opaque-etc1s.ktx2");
    put(empty, kGlobalDataOffset, empty.size());
    put(empty, kGlobalDataLength, 0);
    EXPECT_EQ(refusal(empty), damaged);
}

} // namespace haylen::graphics
