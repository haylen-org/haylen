#include <gtest/gtest.h>

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <stdexcept>
#include <utility>
#include <vector>

#include "gpu/NullDevice.hpp"
#include "graphics/KtxTexture.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/LifetimeSource.hpp"
#include "haylen/core/Result.hpp"
#include "haylen/graphics/Device.hpp"
#include "haylen/graphics/Image.hpp"
#include "haylen/graphics/TextureWriter.hpp"
#include "support/EngineFixture.hpp"

namespace haylen::graphics {

// Writes the files of textures on the headless device, whose reads hand over zeros, so these tests check the shape of each file and the tests of the GPU its values.
class TextureWriterTest : public ::testing::Test {
  protected:
    [[nodiscard]] std::vector<std::uint8_t> encode(const Texture& texture, TextureWriter::Format format, const TextureWriter::Options& options = {}) {
        std::optional<std::vector<std::uint8_t>> written;
        // clang-format off
        TextureWriter::encode(getDevice(), fixture.engine().getJobs(), texture, format, options, [&written](core::Result<std::vector<std::uint8_t>> file) {
            EXPECT_TRUE(file.isOk()) << file.getFailure().message;
            written = file.isOk() ? std::move(file).getValue() : std::vector<std::uint8_t>{};
        }, source.getLifetime());
        // clang-format on
        EXPECT_TRUE(fixture.frameUntil([&written] { return written.has_value(); }));
        return written.value_or(std::vector<std::uint8_t>{});
    }

    [[nodiscard]] Device& getDevice() {
        return fixture.engine().getGraphics();
    }

    test::EngineFixture fixture;
    core::LifetimeSource source;
};

// A KTX2 file keeps the type, the size, the mip levels and the color space of its texture, in bytes for a format that fits them and in half floats of light for the others.
TEST_F(TextureWriterTest, KeepsTheShapeAndTheRangeOfATexture) {
    const auto write = [this](const Texture& texture) { return KtxTexture::read(encode(texture, TextureWriter::Format::Ktx2), Image::kMaxSide, gpu::NullDevice::getDefaultCapabilities()); };
    const KtxTexture cube = write(getDevice().createTexture(Device::TextureData{.type = gpu::Device::TextureType::Cube, .width = 8, .height = 8, .layers = 6}, math::Color::white(), {.mipmaps = true}));
    EXPECT_EQ(cube.type, gpu::Device::TextureType::Cube);
    EXPECT_EQ(cube.format, gpu::Device::PixelFormat::Rgba8Srgb);
    EXPECT_EQ(cube.width, 8);
    EXPECT_EQ(cube.layers, 6);
    EXPECT_EQ(cube.levels.size(), 4U);
    EXPECT_EQ(cube.levels.back().size(), 6U * 4U);

    const std::vector<std::byte> packed(std::size_t{4} * 2U * 3U * 4U);
    const std::array<std::span<const std::byte>, 1> levels{packed};
    const KtxTexture volume = write(getDevice().createTexture(Device::TextureData{.type = gpu::Device::TextureType::Volume, .width = 4, .height = 2, .depth = 3, .format = gpu::Device::PixelFormat::Rg11B10Float, .levels = levels}));
    EXPECT_EQ(volume.type, gpu::Device::TextureType::Volume);
    EXPECT_EQ(volume.format, gpu::Device::PixelFormat::Rgba16Float);
    EXPECT_EQ(volume.depth, 3);
    EXPECT_EQ(volume.levels.front().size(), 4U * 2U * 3U * 8U);
}

TEST_F(TextureWriterTest, FindsTheFormatThatAPathNames) {
    EXPECT_EQ(TextureWriter::findFormat("shots/view.png"), TextureWriter::Format::Png);
    EXPECT_EQ(TextureWriter::findFormat("shots/view.jpg"), TextureWriter::Format::Jpeg);
    EXPECT_EQ(TextureWriter::findFormat("shots/view.jpeg"), TextureWriter::Format::Jpeg);
    EXPECT_EQ(TextureWriter::findFormat("light.exr"), TextureWriter::Format::Exr);
    EXPECT_EQ(TextureWriter::findFormat("sky.v2.ktx2"), TextureWriter::Format::Ktx2);
    EXPECT_EQ(TextureWriter::findFormat("shots.png/view"), std::nullopt);
    EXPECT_EQ(TextureWriter::findFormat("view."), std::nullopt);
}

// A texture that no read takes, a place that the texture lacks, an option out of its range and an option of another format fail at once, and an owner that ends hears nothing.
TEST_F(TextureWriterTest, RefusesWhatItCannotWrite) {
    const Texture texture = getDevice().createTexture(4, 4, math::Color::white());
    const auto refuse = [](core::Result<std::vector<std::uint8_t>>) { FAIL() << "A refused file reached its callback."; };
    const auto write = [&](const Texture& value, TextureWriter::Format format, const TextureWriter::Options& options) { TextureWriter::encode(getDevice(), fixture.engine().getJobs(), value, format, options, refuse, source.getLifetime()); };
    for (const TextureWriter::Format format : {TextureWriter::Format::Png, TextureWriter::Format::Jpeg, TextureWriter::Format::Exr, TextureWriter::Format::Ktx2}) {
        EXPECT_THROW(write({}, format, {}), std::invalid_argument);
        EXPECT_THROW(write(texture, format, {.place = {.layer = 1}}), std::invalid_argument);
        write(texture, format, {});

        if (format != TextureWriter::Format::Ktx2) {
            EXPECT_THROW(write(texture, format, {.compression = 3}), std::invalid_argument);
        }

        if (format != TextureWriter::Format::Jpeg) {
            EXPECT_THROW(write(texture, format, {.quality = 90}), std::invalid_argument);
        }
    }

    EXPECT_THROW(write(texture, TextureWriter::Format::Ktx2, {.compression = 0}), std::invalid_argument);
    EXPECT_THROW(write(texture, TextureWriter::Format::Jpeg, {.quality = 101}), std::invalid_argument);

    source.end();
    fixture.frames(5);
    EXPECT_EQ(getDevice().getPendingReadCount(), 0U);
}

} // namespace haylen::graphics
