#include <gtest/gtest.h>

#include <algorithm>
#include <array>
#include <cstddef>
#include <functional>
#include <initializer_list>
#include <memory>
#include <optional>
#include <span>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

#include "gpu/ImageInfo.hpp"
#include "gpu/NullDevice.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/JobSystem.hpp"
#include "haylen/core/LifetimeSource.hpp"
#include "haylen/core/Result.hpp"
#include "haylen/graphics/Device.hpp"
#include "haylen/graphics/Texture.hpp"
#include "haylen/graphics/TextureCompression.hpp"
#include "haylen/math/Color.hpp"
#include "haylen/platform/Event.hpp"
#include "support/EngineFixture.hpp"

namespace haylen::graphics {

// Asks for the compression of textures on a device that records its frames, while the GPU tests read the blocks.
class TextureCompressionTest : public ::testing::Test {
  protected:
    using Format = gpu::Device::PixelFormat;

    // The answer of a device with the capabilities for a texture of a format.
    [[nodiscard]] static TextureCompression::Support ask(const gpu::Device::Capabilities& capabilities, Format source, const TextureCompression& options = {}, int side = 8) {
        core::JobSystem jobs([](const std::string& error) { ADD_FAILURE() << error; });
        Device device(std::make_unique<gpu::NullDevice>(gpu::Language::None, capabilities), jobs);
        return device.getCompressionSupport(makeTexture(device, source, side), options);
    }

    // A device whose GPU writes the blocks of the formats alone.
    [[nodiscard]] static gpu::Device::Capabilities taking(std::initializer_list<Format> formats) {
        gpu::Device::Capabilities capabilities = gpu::NullDevice::getDefaultCapabilities();
        for (gpu::Device::FormatSupport& support : capabilities.formats) {
            support.blockCopies = false;
        }

        for (const Format format : formats) {
            capabilities.getFormat(format).blockCopies = true;
        }

        return capabilities;
    }

    [[nodiscard]] static Texture makeTexture(Device& device, Format format, int side) {
        const std::vector<std::byte> pixels(gpu::ImageInfo::getLevelBytes({.width = side, .height = side, .format = format}, 0));
        const std::array<std::span<const std::byte>, 1> levels{std::span(pixels)};
        return device.createTexture(Device::TextureData{.width = side, .height = side, .format = format, .levels = levels}, {.mipmaps = false});
    }

    // The sentence of the refusal of a call, or an empty text when it goes through.
    [[nodiscard]] static std::string refusal(const std::function<void()>& call) {
        try {
            call();
        } catch (const std::invalid_argument& error) {
            return error.what();
        }

        return {};
    }
};

// A texture takes the best format of the device for its channels, its range and its alpha, in the form that decodes sRGB when its own format does.
TEST_F(TextureCompressionTest, PicksTheFormatThatSuitsTheTextureAndTheDevice) {
    const gpu::Device::Capabilities desktop = taking({Format::Bc1, Format::Bc3, Format::Bc4, Format::Bc5, Format::Bc6hUfloat, Format::Bc7});
    EXPECT_EQ(ask(desktop, Format::Rgba8).format, Format::Bc7);
    EXPECT_EQ(ask(desktop, Format::Rgba8Srgb).format, Format::Bc7Srgb);
    EXPECT_EQ(ask(desktop, Format::Rgba8Srgb, {.format = Format::Bc1}).format, Format::Bc1Srgb);
    EXPECT_EQ(ask(desktop, Format::Rgba16Float).format, Format::Bc6hUfloat);
    EXPECT_EQ(ask(desktop, Format::R8).format, Format::Bc4);
    EXPECT_EQ(ask(desktop, Format::Rg8).format, Format::Bc5);

    const gpu::Device::Capabilities modest = taking({Format::Etc2Rgb8, Format::Etc2Rgba8, Format::EacR11, Format::EacRg11});
    EXPECT_EQ(ask(modest, Format::Rgba8).format, Format::Etc2Rgba8);
    EXPECT_EQ(ask(modest, Format::Rgba8, {.alpha = false}).format, Format::Etc2Rgb8);
    EXPECT_EQ(ask(modest, Format::Rg8).format, Format::EacRg11);
}

// A device that lacks what a compression takes answers with the reason, and a compression that the app asks for anyway throws it instead of handing over a texture that nothing compressed.
TEST_F(TextureCompressionTest, SaysWhyADeviceCompressesNoTexture) {
    gpu::Device::Capabilities plain = gpu::NullDevice::getDefaultCapabilities();
    plain.compute = false;
    EXPECT_FALSE(ask(plain, Format::Rgba8).format);
    EXPECT_NE(ask(plain, Format::Rgba8).reason.find("runs no compute programs"), std::string::npos);
    EXPECT_NE(ask(taking({Format::Bc7}), Format::Rgba8, {.format = Format::Astc4x4}).reason.find("takes no blocks of the format \"astc4x4\""), std::string::npos);
    EXPECT_NE(ask(taking({Format::Bc7}), Format::Rgba16Float).reason.find("a texture of the format \"rgba16Float\""), std::string::npos);

    gpu::Device::Capabilities small = gpu::NullDevice::getDefaultCapabilities();
    small.maxStorageBufferSize = 4096;
    EXPECT_NE(ask(small, Format::Rgba8, {}, 128).reason.find("the storage buffers of this device hold at most 4096"), std::string::npos);

    core::JobSystem jobs([](const std::string& error) { ADD_FAILURE() << error; });
    Device device(std::make_unique<gpu::NullDevice>(gpu::Language::None, plain), jobs);
    EXPECT_THROW(device.compressTexture(makeTexture(device, Format::Rgba8, 8), {}, [](core::Result<Texture>) { FAIL() << "A refused compression reached its callback."; }), std::runtime_error);
    EXPECT_EQ(device.getPendingCompressionCount(), 0U);
}

// A texture that no device compresses is a mistake of the app, whose sentence says what to change.
TEST_F(TextureCompressionTest, RefusesTexturesAndTargetsThatHoldNoBlocks) {
    test::EngineFixture fixture;
    Device& device = fixture.engine().getGraphics();
    const Texture flat = makeTexture(device, Format::Rgba8, 8);
    const auto refuse = [&device](const Texture& source, const TextureCompression& options) { return refusal([&] { static_cast<void>(device.getCompressionSupport(source, options)); }); };

    EXPECT_NE(refuse({}, {}).find("needs a valid texture"), std::string::npos);
    EXPECT_NE(refuse(makeTexture(device, Format::Rgba8, 6), {}).find("multiples of 4, not 6 by 6"), std::string::npos);
    EXPECT_NE(refuse(flat, {.format = Format::Bc2}).find("not \"bc2\""), std::string::npos);
    EXPECT_NE(refuse(flat, {.target = flat}).find("a texture that a compression made before"), std::string::npos);
    EXPECT_NE(refuse(flat, {.sampling = Texture::Options{.mipmaps = true}}).find("this texture has none"), std::string::npos);
    const Texture volume = device.createTexture(Device::TextureData{.type = gpu::Device::TextureType::Volume, .width = 8, .height = 8, .depth = 4}, math::Color::white());
    EXPECT_NE(refuse(volume, {}).find("no slices of a volume"), std::string::npos);

    std::optional<Texture> made;
    device.compressTexture(flat, {}, [&made](core::Result<Texture> texture) { made = std::move(texture).getValue(); });
    ASSERT_TRUE(fixture.frameUntil([&made] { return made.has_value(); }));
    EXPECT_NE(refuse(*made, {}).find("not one of the format \"bc7\""), std::string::npos);
    EXPECT_NE(refuse(flat, {.format = Format::Bc1, .target = *made}).find("keeps its format \"bc7\""), std::string::npos);
    EXPECT_NE(refuse(makeTexture(device, Format::Rgba8, 16), {.target = *made}).find("this one is 8 by 8 pixels"), std::string::npos);
    EXPECT_TRUE(refuse(flat, {.target = *made}).empty());
}

// A texture of 1024 by 1024 pixels encodes the blocks of 512 by 512 pixels in each frame, so it takes four, copies them all in the last one and samples as its source does.
TEST_F(TextureCompressionTest, BoundsTheBlocksOfAFrame) {
    test::EngineFixture fixture;
    Device& device = fixture.engine().getGraphics();

    // The first compression waits for its encoder, which compiles in the background, so the next one starts to encode in its first frame.
    std::optional<Texture> first;
    device.compressTexture(makeTexture(device, Format::Rgba8, 8), {}, [&first](core::Result<Texture> texture) { first = std::move(texture).getValue(); });
    ASSERT_TRUE(fixture.frameUntil([&first] { return first.has_value(); }));

    const Texture source = device.createTexture(Device::TextureData{.width = 1024, .height = 1024}, math::Color::white(), {.filter = Texture::Filter::Linear, .wrapU = Texture::Wrap::Repeat, .mipmaps = false});
    std::optional<Texture> made;
    device.compressTexture(source, {}, [&made](core::Result<Texture> texture) { made = std::move(texture).getValue(); });
    for (int frame = 0; frame < 3; ++frame) {
        fixture.frames(1);
        EXPECT_FALSE(made.has_value()) << "Frame " << frame;
        EXPECT_EQ(device.getPendingCompressionCount(), 1U);
        EXPECT_EQ(fixture.device().getGpu().getLastFrame().blockCopies, 0);
    }

    fixture.frames(1);
    ASSERT_TRUE(made.has_value());
    EXPECT_EQ(fixture.device().getGpu().getLastFrame().blockCopies, 1);
    EXPECT_EQ(device.getPendingCompressionCount(), 0U);
    EXPECT_EQ(made->getFormat(), Format::Bc7);
    EXPECT_EQ(made->getOptions().filter, Texture::Filter::Linear);
    EXPECT_EQ(made->getOptions().wrapU, Texture::Wrap::Repeat);
    EXPECT_EQ(made->getColorSpace(), source.getColorSpace());

    // A compression whose owner ends while its blocks encode never calls back.
    core::LifetimeSource owner;
    device.compressTexture(source, {}, [](core::Result<Texture>) { FAIL() << "A compression reached an owner that ended."; }, owner.getLifetime());
    fixture.frames(1);
    owner.end();
    fixture.frames(4);
    EXPECT_EQ(device.getPendingCompressionCount(), 0U);
}

// A texture that takes several frames keeps the pipeline of its encoder, also when the system runs low on memory between them and the pipelines that nothing uses leave.
TEST_F(TextureCompressionTest, KeepsItsEncoderWhileItsBlocksTakeManyFrames) {
    test::EngineFixture fixture;
    Device& device = fixture.engine().getGraphics();
    std::optional<Texture> first;
    device.compressTexture(makeTexture(device, Format::Rgba8, 8), {}, [&first](core::Result<Texture> texture) { first = std::move(texture).getValue(); });
    ASSERT_TRUE(fixture.frameUntil([&first] { return first.has_value(); }));

    const Texture source = device.createTexture(Device::TextureData{.width = 1024, .height = 1024}, math::Color::white(), {.mipmaps = false});
    std::optional<Texture> made;
    device.compressTexture(source, {}, [&made](core::Result<Texture> texture) { made = std::move(texture).getValue(); });
    for (int frame = 0; frame < 4; ++frame) {
        EXPECT_FALSE(made.has_value());
        device.followPipelines(Device::kPipelineRound);
        fixture.engine().handleEvent({.type = platform::Event::Type::LowMemory, .memoryLevel = platform::Event::MemoryLevel::Warning});
        fixture.frames(1);
    }

    EXPECT_TRUE(made.has_value());
    EXPECT_EQ(fixture.engine().getError(), nullptr);
}

// A compression copies its source in its first frame, and its blocks wait there without holding a frame up while the encoder compiles in the background.
TEST_F(TextureCompressionTest, EncodesOnceItsEncoderCompiled) {
    test::EngineFixture fixture;
    fixture.device().getGpu().holdPipelines(true);
    Device& device = fixture.engine().getGraphics();
    std::optional<Texture> made;
    device.compressTexture(makeTexture(device, Format::Rgba8, 8), {}, [&made](core::Result<Texture> texture) { made = std::move(texture).getValue(); });
    fixture.frames(1);
    const std::size_t copies = fixture.device().getGpu().getLastFrame().passes.size();
    for (int frame = 0; frame < 3; ++frame) {
        fixture.frames(1);
        EXPECT_EQ(fixture.device().getGpu().getLastFrame().dispatches, 0);
        EXPECT_EQ(fixture.device().getGpu().getLastFrame().passes.size(), copies - 1) << "Only the first frame copies the one layer of the source.";
    }

    EXPECT_FALSE(made.has_value());
    EXPECT_EQ(device.getPendingCompressionCount(), 1U);
    fixture.device().getGpu().holdPipelines(false);
    EXPECT_TRUE(fixture.frameUntil([&made] { return made.has_value(); }));
}

// The blocks that only the GPU held go with a lost device, so the restored texture is named for the app to compress it again, and a compression that had not finished fails with the reason.
TEST_F(TextureCompressionTest, NamesACompressedTextureThatALostDeviceEmptied) {
    test::EngineFixture fixture;
    Device& device = fixture.engine().getGraphics();
    const Texture source = makeTexture(device, Format::Rgba8, 1024);
    std::vector<Texture> restored;
    core::LifetimeSource listener;
    fixture.engine().getEvents().on<Device::GraphicsRestored>([&restored](const Device::GraphicsRestored& event, core::EventBus::Event&) { restored = event.textures; }, {.owner = listener.getLifetime()});

    std::optional<Texture> made;
    device.compressTexture(source, {}, [&made](core::Result<Texture> texture) { made = std::move(texture).getValue(); });
    ASSERT_TRUE(fixture.frameUntil([&made] { return made.has_value(); }));

    std::string failure;
    // clang-format off
    device.compressTexture(source, {}, [&failure](core::Result<Texture> texture) {
        EXPECT_FALSE(texture.isOk());
        failure = texture.getFailure().message;
    });
    // clang-format on
    fixture.frames(1);
    fixture.device().getGpu().lose();
    ASSERT_TRUE(fixture.frameUntil([&restored] { return !restored.empty(); }));
    EXPECT_NE(failure.find("lost before the compression finished"), std::string::npos);
    EXPECT_NE(std::ranges::find(restored, *made), restored.end());

    std::optional<Texture> again;
    device.compressTexture(source, {.target = *made}, [&again](core::Result<Texture> texture) { again = std::move(texture).getValue(); });
    ASSERT_TRUE(fixture.frameUntil([&again] { return again.has_value(); }));
    EXPECT_EQ(*again, *made);
    const Device::GraphicsRestored left = device.describeRestored();
    EXPECT_EQ(std::ranges::find(left.textures, *made), left.textures.end()) << "A texture that took its blocks again is no longer empty.";
}

} // namespace haylen::graphics
