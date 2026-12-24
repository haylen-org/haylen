#include <gtest/gtest.h>

#include <atomic>
#include <cstdint>
#include <memory>
#include <stdexcept>
#include <string>
#include <vector>

#include "gpu/NullDevice.hpp"
#include "haylen/core/Connection.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/JobSystem.hpp"
#include "haylen/core/LifetimeSource.hpp"
#include "haylen/graphics/Device.hpp"
#include "haylen/graphics/ExternalTexture.hpp"
#include "haylen/graphics/ExternalTextures.hpp"
#include "haylen/graphics/TextureResource.hpp"
#include "haylen/math/Color.hpp"
#include "support/EngineFixture.hpp"

namespace haylen::graphics {

class ExternalTextureTest : public ::testing::Test {
  protected:
    // A frame of `width` by `height` opaque pixels whose bytes are all the seed.
    [[nodiscard]] static ExternalTexture::Frame makeFrame(int width, int height, std::uint8_t seed, double timestamp) {
        return {.pixels = std::vector<std::uint8_t>(static_cast<std::size_t>(width) * static_cast<std::size_t>(height) * 4U, seed), .width = width, .height = height, .timestamp = timestamp};
    }

    // A frame of a buffer of the platform of `width` by 2 pixels, whose release counts in `releases`.
    [[nodiscard]] static ExternalTexture::BufferFrame makeBuffer(gpu::FrameKind kind, int width, std::atomic<int>& releases, double timestamp) {
        return {.frame = {.kind = kind, .handle = 1, .width = width, .height = 2, .release = [&releases]() { ++releases; }}, .timestamp = timestamp};
    }

    test::EngineFixture fixture;
};

// A producer that fills the frame it gets back reuses the storage of the older frames, so no frame allocates once the sizes settle.
TEST_F(ExternalTextureTest, HandsBackTheStorageOfAnOlderFrame) {
    ExternalTexture picture(0, 0);
    ExternalTexture::Frame first = makeFrame(2, 2, 1, 1.0);
    const std::uint8_t* firstPixels = first.pixels.data();
    picture.push(first);
    EXPECT_TRUE(first.pixels.empty()) << "The texture held no frame before, so it hands back empty storage.";

    ExternalTexture::Frame second = makeFrame(2, 2, 2, 2.0);
    picture.push(second);
    EXPECT_EQ(second.pixels.data(), firstPixels) << "The frame that the app never received comes back to the producer.";
    EXPECT_TRUE(picture.hasNewFrame());

    EXPECT_TRUE(picture.update(fixture.engine().getGraphics()));
    EXPECT_EQ(picture.getFrameCount(), 1U);
    EXPECT_EQ(picture.getTimestamp(), 2.0);
    EXPECT_FALSE(picture.hasNewFrame());

    ExternalTexture::Frame empty{.pixels = {}, .width = 0, .height = 2};
    EXPECT_THROW(picture.push(empty), std::invalid_argument);
    ExternalTexture::Frame truncated{.pixels = std::vector<std::uint8_t>(4, 0), .width = 2, .height = 2};
    EXPECT_THROW(picture.push(truncated), std::invalid_argument);
    EXPECT_THROW(ExternalTexture(-1, 0), std::invalid_argument);
}

// The graphics plugin uploads the textures of the engine at the start of a frame, once each, while an owner holds them.
TEST_F(ExternalTextureTest, UploadsEveryTextureOnceAFrameWhileAnOwnerHoldsIt) {
    ExternalTextures& textures = fixture.engine().getService<ExternalTextures>();
    const auto picture = std::make_shared<ExternalTexture>(0, 0);
    core::LifetimeSource scene;
    core::LifetimeSource menu;
    const core::Connection fromScene = textures.add(picture, scene.getLifetime());
    core::Connection fromMenu = textures.add(picture, menu.getLifetime());

    ExternalTexture::Frame frame = makeFrame(4, 2, 9, 0.5);
    picture->push(frame);
    fixture.frames(1);
    EXPECT_EQ(picture->getFrameCount(), 1U);
    EXPECT_EQ(picture->getTexture(fixture.engine().getGraphics()).getWidth(), 4);

    // The texture stays while the menu holds it after the scene ended, and a blocked connection skips it.
    scene.end();
    frame = makeFrame(4, 2, 10, 1.0);
    picture->push(frame);
    fixture.frames(1);
    EXPECT_EQ(picture->getFrameCount(), 2U);
    EXPECT_FALSE(fromScene.isConnected());

    fromMenu.setBlocked(true);
    frame = makeFrame(4, 2, 11, 1.5);
    picture->push(frame);
    fixture.frames(1);
    EXPECT_EQ(picture->getFrameCount(), 2U);
    EXPECT_TRUE(picture->hasNewFrame());

    fromMenu.disconnect();
    fixture.frames(1);
    EXPECT_EQ(picture->getFrameCount(), 2U);
    EXPECT_EQ(textures.size(), 0U);
}

// The GPU converts the buffer of a frame into the image of the texture in the frame that it arrives, the buffer goes back to its producer once the conversion read it, a frame that the app never received goes back at once, the texture keeps its image for the frames of its size, 10-bit video converts into half floats, and pixels replace a frame as they replace pixels.
TEST_F(ExternalTextureTest, ConvertsTheBufferOfEachFrameAndGivesItBack) {
    std::atomic<int> releases = 0;
    ExternalTextures& textures = fixture.engine().getService<ExternalTextures>();
    const auto picture = std::make_shared<ExternalTexture>(0, 0);
    core::LifetimeSource scene;
    const core::Connection held = textures.add(picture, scene.getLifetime());
    const gpu::NullDevice& gpu = fixture.device().getGpu();
    const Texture& texture = picture->getTexture(fixture.engine().getGraphics());

    picture->push(makeBuffer(gpu::FrameKind::HardwareBuffer, 4, releases, 0.5));
    fixture.frames(1);
    const gpu::NullDevice::FrameRecord& converted = gpu.getLastFrame();
    ASSERT_FALSE(converted.passes.empty());
    EXPECT_EQ(converted.passes.front().load, gpu::Device::Load::DontCare);
    EXPECT_EQ(converted.passes.front().format, gpu::Device::PixelFormat::Rgba8);
    EXPECT_EQ(converted.passes.front().draws, 1) << "One pass converts the frame before the passes of the renderers.";
    EXPECT_TRUE(texture.getResource()->isFrame());
    EXPECT_EQ(texture.getWidth(), 4);
    EXPECT_EQ(texture.getResource()->getBytes(), 4U * 2U * 4U);
    EXPECT_EQ(picture->getTimestamp(), 0.5);
    EXPECT_EQ(gpu.getFrameImageCount(), 0U);
    EXPECT_EQ(releases.load(), 1) << "The buffer goes back to its producer once the conversion read it.";

    picture->push(makeBuffer(gpu::FrameKind::HardwareBuffer, 6, releases, 1.0));
    picture->push(makeBuffer(gpu::FrameKind::HardwareBuffer, 8, releases, 1.5));
    EXPECT_EQ(releases.load(), 2) << "The frame that the app never received goes back to its producer at the push that replaces it.";
    fixture.frames(1);
    EXPECT_EQ(texture.getWidth(), 8);
    EXPECT_EQ(picture->getFrameCount(), 2U);
    EXPECT_EQ(picture->getCopiedFrameCount(), 0U) << "The GPU converts the buffers without a copy on the CPU.";
    EXPECT_EQ(releases.load(), 3);

    const gpu::Device::Image image = texture.getResource()->getImage();
    picture->push(makeBuffer(gpu::FrameKind::HardwareBuffer, 8, releases, 2.0));
    fixture.frames(1);
    EXPECT_EQ(texture.getResource()->getImage(), image) << "A frame of the size of the image converts into the same image.";
    EXPECT_EQ(releases.load(), 4);

    ExternalTexture::BufferFrame deep = makeBuffer(gpu::FrameKind::HardwareBuffer, 8, releases, 2.5);
    deep.frame.format = gpu::FrameFormat::P010;
    picture->push(std::move(deep));
    fixture.frames(1);
    EXPECT_EQ(texture.getResource()->getFormat(), gpu::Device::PixelFormat::Rgba16Float);
    EXPECT_EQ(releases.load(), 5);

    ExternalTexture::Frame pixels = makeFrame(2, 2, 7, 3.0);
    picture->push(pixels);
    fixture.frames(1);
    EXPECT_FALSE(texture.getResource()->isFrame());
    EXPECT_EQ(picture->getCopiedFrameCount(), 1U);
    EXPECT_EQ(texture.getWidth(), 2);
    EXPECT_EQ(releases.load(), 5);

    // The next engine starts with a transparent texture of the size of the buffer, and not with the pixels of the frame before it.
    picture->push(makeBuffer(gpu::FrameKind::HardwareBuffer, 8, releases, 3.5));
    fixture.frames(1);
    EXPECT_EQ(releases.load(), 6);
    picture->detach();
    EXPECT_EQ(picture->getTexture(fixture.engine().getGraphics()).getWidth(), 8);

    {
        ExternalTexture pending(0, 0);
        pending.push(makeBuffer(gpu::FrameKind::HardwareBuffer, 4, releases, 4.0));
    }

    EXPECT_EQ(releases.load(), 7) << "A texture that ends lets go of the buffer that no update received.";
}

// A device that keeps no buffer, such as one that copies each frame or one that was lost, gives the buffer back during the import, and the producer lets go of the texture as it hears that.
TEST_F(ExternalTextureTest, AProducerLetsGoOfTheTextureAsItsBufferComesBack) {
    Device& device = fixture.engine().getGraphics();
    auto shown = std::make_unique<Texture>(device.createDynamicTexture(2, 2, math::Color::white()));
    fixture.device().getGpu().lose();
    device.replaceTexture(*shown, {.kind = gpu::FrameKind::HardwareBuffer, .handle = 1, .width = 4, .height = 2, .release = [&shown]() { shown.reset(); }});
    EXPECT_EQ(shown, nullptr);
}

// A buffer of a kind that the graphics API does not import fails its update with a sentence that names the kind and the API, and once an engine drew the texture its push fails at once, with the release of the frame run each time, while a producer asks which kinds show before it pushes.
TEST_F(ExternalTextureTest, RefusesAKindOfBufferThatTheGraphicsApiDoesNotImport) {
    std::atomic<int> releases = 0;
    gpu::Device::Capabilities capabilities = gpu::NullDevice::getDefaultCapabilities();
    capabilities.frameImports = static_cast<std::uint8_t>(1U << static_cast<unsigned>(gpu::FrameKind::PixelBuffer));
    core::JobSystem jobs([](const std::string& error) { ADD_FAILURE() << error; });
    Device device(std::make_unique<gpu::NullDevice>(gpu::Language::None, capabilities, gpu::Api::Vulkan), jobs);
    ExternalTexture picture(0, 0);
    const std::string refusal = "The graphics API \"vulkan\" of this device does not show the hardware buffers of Android, so it cannot show the frame without a copy. Push the pixels of the frame instead.";

    EXPECT_FALSE(picture.importsFrames(gpu::FrameKind::PixelBuffer, gpu::FrameFormat::Rgba8)) << "No engine drew the texture yet.";
    picture.push(makeBuffer(gpu::FrameKind::HardwareBuffer, 4, releases, 0.0));
    try {
        static_cast<void>(picture.update(device));
        ADD_FAILURE() << "The update shows a buffer that the device does not import.";
    } catch (const std::invalid_argument& error) {
        EXPECT_EQ(error.what(), refusal);
    }

    EXPECT_EQ(releases.load(), 1);
    EXPECT_TRUE(picture.importsFrames(gpu::FrameKind::PixelBuffer, gpu::FrameFormat::Rgba8));
    EXPECT_FALSE(picture.importsFrames(gpu::FrameKind::HardwareBuffer, gpu::FrameFormat::Rgba8));

    try {
        picture.push(makeBuffer(gpu::FrameKind::HardwareBuffer, 4, releases, 1.0));
        ADD_FAILURE() << "The push takes a buffer that the device of the last update does not import.";
    } catch (const std::invalid_argument& error) {
        EXPECT_EQ(error.what(), refusal);
    }

    EXPECT_EQ(releases.load(), 2);

    picture.push(makeBuffer(gpu::FrameKind::PixelBuffer, 4, releases, 2.0));
    EXPECT_TRUE(picture.update(device));
    EXPECT_TRUE(picture.getTexture(device).getResource()->isFrame());
    EXPECT_EQ(releases.load(), 2);
}

// A frame of 10-bit video, which converts into half floats, goes back to the producer of a device that draws no half floats with a sentence that names the format, at the update and once the device is known at the push, while a frame of BGRA pixels converts into RGBA.
TEST_F(ExternalTextureTest, RefusesTenBitVideoOnADeviceThatDrawsNoHalfFloats) {
    std::atomic<int> releases = 0;
    gpu::Device::Capabilities capabilities = gpu::NullDevice::getDefaultCapabilities();
    capabilities.getFormat(gpu::Device::PixelFormat::Rgba16Float).render = false;
    core::JobSystem jobs([](const std::string& error) { ADD_FAILURE() << error; });
    Device device(std::make_unique<gpu::NullDevice>(gpu::Language::None, capabilities, gpu::Api::Direct3D11), jobs);
    ExternalTexture picture(0, 0);
    const std::string refusal = "The graphics API \"direct3D11\" of this device does not draw frames of 10-bit video in two planes, so it cannot show the frame without a copy. Push the frame in a format that it draws, or its pixels.";

    ExternalTexture::BufferFrame deep = makeBuffer(gpu::FrameKind::SharedHandle, 4, releases, 0.0);
    deep.frame.format = gpu::FrameFormat::P010;
    picture.push(std::move(deep));
    try {
        static_cast<void>(picture.update(device));
        ADD_FAILURE() << "The update shows a format that the device does not draw.";
    } catch (const std::invalid_argument& error) {
        EXPECT_EQ(error.what(), refusal);
    }

    EXPECT_EQ(releases.load(), 1);

    ExternalTexture::BufferFrame again = makeBuffer(gpu::FrameKind::SharedHandle, 4, releases, 1.0);
    again.frame.format = gpu::FrameFormat::P010;
    try {
        picture.push(std::move(again));
        ADD_FAILURE() << "The push takes a format that the device of the last update does not draw.";
    } catch (const std::invalid_argument& error) {
        EXPECT_EQ(error.what(), refusal);
    }

    EXPECT_EQ(releases.load(), 2);

    ExternalTexture::BufferFrame colors = makeBuffer(gpu::FrameKind::SharedHandle, 4, releases, 2.0);
    colors.frame.format = gpu::FrameFormat::Bgra8;
    picture.push(std::move(colors));
    EXPECT_TRUE(picture.update(device));
    EXPECT_EQ(picture.getTexture(device).getResource()->getFormat(), gpu::Device::PixelFormat::Rgba8);
}

} // namespace haylen::graphics
