#include <gtest/gtest.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <limits>
#include <memory>
#include <optional>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "gpu/NullDevice.hpp"
#include "haylen/2d/graphics/Renderer2D.hpp"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/JobSystem.hpp"
#include "haylen/core/LifetimeSource.hpp"
#include "haylen/core/Result.hpp"
#include "haylen/gpu/DeviceClient.hpp"
#include "haylen/graphics/Device.hpp"
#include "haylen/graphics/FrameComposer.hpp"
#include "haylen/graphics/GpuObject.hpp"
#include "haylen/graphics/Image.hpp"
#include "haylen/graphics/ImageDecoders.hpp"
#include "haylen/graphics/RenderTarget.hpp"
#include "haylen/graphics/TextureImage.hpp"
#include "haylen/graphics/TextureResource.hpp"
#include "haylen/graphics/Viewport.hpp"
#include "haylen/math/Insets.hpp"
#include "support/AllocationTracker.hpp"
#include "support/EngineFixture.hpp"
#include "support/FrameRenderer.hpp"
#include "support/TestFiles.hpp"
#include "support/TestPaths.hpp"

namespace haylen::graphics {

TEST(ImageTest, CreatesDecodesAndEditsPixels) {
    graphics::Image image(4, 2, math::Color::fromHex(0xFFFF0000U));
    EXPECT_EQ(image.getWidth(), 4);
    EXPECT_EQ(image.getHeight(), 2);
    EXPECT_FALSE(image.isEmpty());
    EXPECT_EQ(image.getPixel(3, 1), math::Color::fromHex(0xFFFF0000U));
    EXPECT_EQ(image.getPixel(9, 9), math::Color::transparent());

    image.setPixel(1, 1, math::Color::white());
    image.setPixel(-1, 0, math::Color::white());
    EXPECT_EQ(image.getPixel(1, 1), math::Color::white());

    const graphics::Image decoded = graphics::Image::decode(test::TestFiles::pngImage(3, 5, 0xFF00FF00U));
    EXPECT_EQ(decoded.getWidth(), 3);
    EXPECT_EQ(decoded.getPixel(2, 4), math::Color::fromHex(0xFF00FF00U));
    EXPECT_THROW(static_cast<void>(graphics::Image::decode(test::TestFiles::bytes("not an image"))), std::runtime_error);
    EXPECT_THROW(graphics::Image(2, 2, std::vector<std::uint8_t>(3)), std::invalid_argument);
    EXPECT_THROW(graphics::Image(-1, 2), std::invalid_argument);

    // A side past the longest an image has fails before any pixel is allocated.
    test::AllocationTracker tracker;
    EXPECT_THROW(graphics::Image(std::numeric_limits<int>::max(), std::numeric_limits<int>::max()), std::invalid_argument);
    EXPECT_THROW(graphics::Image(graphics::Image::kMaxSide + 1, 1), std::invalid_argument);
    EXPECT_LT(tracker.getLargest(), 1024U);
}

TEST(ImageTest, RefusesAnImageWhoseHeaderDeclaresASideTooLongBeforeDecodingIt) {
    // The width and the height of the header of a PNG file are the big-endian numbers at bytes 16 and 20.
    std::vector<std::uint8_t> png = test::TestFiles::pngImage(4, 4, 0xFFFF0000U);
    const std::uint32_t width = graphics::Image::kMaxSide + 1;
    const std::uint32_t height = 16000;
    for (std::size_t index = 0; index < 4; ++index) {
        png[16 + index] = static_cast<std::uint8_t>(width >> (24U - index * 8U));
        png[20 + index] = static_cast<std::uint8_t>(height >> (24U - index * 8U));
    }

    // The decoder reads the header with buffers of its own, far smaller than the pixels it declares.
    test::AllocationTracker tracker;

    try {
        static_cast<void>(graphics::Image::decode(png));
        FAIL() << "The image decoded.";
    } catch (const std::runtime_error& error) {
        EXPECT_STREQ(error.what(), "The image of 16385 by 16000 pixels is too large to decode. The image may have at most 16384 pixels on a side.");
    }

    EXPECT_LT(tracker.getLargest(), 64U * 1024U);
    EXPECT_THROW(static_cast<void>(graphics::Image::decode(test::TestFiles::pngImage(4, 4, 0xFFFF0000U), 3)), std::runtime_error);
    EXPECT_THROW(static_cast<void>(graphics::Image::decode(png, 0)), std::invalid_argument);
}

TEST(ImageTest, RefusesAGifWithoutWidth) {
    // A GIF file whose screen is 0 pixels wide and 4 tall, with a global color table of two colors and no frame, which the decoder would hand over without pixels.
    const std::vector<std::uint8_t> gif = {'G', 'I', 'F', '8', '9', 'a', 0, 0, 4, 0, 0x80, 0, 0, 0, 0, 0, 255, 255, 255, 0x2C, 0, 0, 0, 0, 0, 0, 4, 0, 0, 2, 2, 0x44, 0x01, 0, 0x3B};
    try {
        graphics::Image image = graphics::Image::decode(gif);
        image.buildMipmaps();
        FAIL() << "The image decoded.";
    } catch (const std::runtime_error& error) {
        EXPECT_STREQ(error.what(), "The image of 0 by 4 pixels has no pixels to decode.");
    }
}

TEST(ImageTest, StopsADecodeWhoseDataInflatesPastItsImage) {
    // The pixels of a large image in the header of an image of one pixel inflate to far more than that pixel needs.
    std::vector<std::uint8_t> png = graphics::Image(1024, 1024).encodePng();
    for (std::size_t index = 16; index < 24; ++index) {
        png[index] = index % 4 == 3 ? 1 : 0;
    }

    test::AllocationTracker tracker;

    try {
        static_cast<void>(graphics::Image::decode(png));
        FAIL() << "The image decoded.";
    } catch (const std::runtime_error& error) {
        EXPECT_STREQ(error.what(), "The image could not be decoded, because its data holds more than an image of 1 by 1 pixels.");
    }

    EXPECT_LT(tracker.getLargest(), 256U * 1024U);
}

TEST(ImageTest, KeepsTheBufferTheDecoderFilledInsteadOfACopy) {
    graphics::Image source(512, 512);
    source.fill({0, 0, 256, 512}, math::Color::fromHex(0xFF3366CCU));
    const std::vector<std::uint8_t> png = source.encodePng();
    const std::size_t pixelBytes = 512U * 512U * 4U;

    // The decoder needs the inflated rows and the pixels, and a copy of the pixels would add a third buffer of their size.
    test::AllocationTracker tracker;
    const graphics::Image decoded = graphics::Image::decode(png);
    EXPECT_EQ(decoded.getPixel(300, 7), math::Color::transparent());
    EXPECT_EQ(decoded.getPixel(7, 300), math::Color::fromHex(0xFF3366CCU));
    EXPECT_LT(tracker.getTotal(), pixelBytes * 5U / 2U);
}

TEST(ImageTest, FillsBlitsCropsAndExtrudesAreas) {
    const math::Color red = math::Color::fromHex(0xFFFF0000U);
    const math::Color blue = math::Color::fromHex(0xFF0000FFU);
    graphics::Image image(8, 8);
    image.fill({-2, -2, 4, 4}, red);
    EXPECT_EQ(image.getPixel(1, 1), red);
    EXPECT_EQ(image.getPixel(2, 2), math::Color::transparent());

    // A blit clips to both images, and blending mixes the straight colors by alpha.
    graphics::Image stamp(4, 4, blue.withAlpha(0.5F));
    image.blit(stamp, {0, 0, 4, 4}, 6, -2);
    EXPECT_EQ(image.getPixel(7, 1).toRgba8(), stamp.getPixel(0, 0).toRgba8());
    EXPECT_EQ(image.getPixel(5, 1), math::Color::transparent());
    image.blit(stamp, {0, 0, 1, 1}, 1, 1, graphics::Image::BlitMode::Blend);
    const math::Color mixed = image.getPixel(1, 1);
    EXPECT_NEAR(mixed.r, 0.5F, 0.01F);
    EXPECT_NEAR(mixed.b, 0.5F, 0.01F);
    EXPECT_NEAR(mixed.a, 1.0F, 0.01F);
    image.blit(image, {0, 0, 2, 2}, 1, 0);
    EXPECT_EQ(image.getPixel(1, 0), red);

    const graphics::Image corner = image.crop({0, 0, 2, 2});
    EXPECT_EQ(corner.getWidth(), 2);
    EXPECT_EQ(corner.getPixel(0, 0), red);
    EXPECT_THROW(static_cast<void>(image.crop({6, 6, 4, 4})), std::out_of_range);
    // An area whose far edge passes the largest int is outside the image, never a wrapped sum that fits, and a fill clips it to the image.
    graphics::Image wide(8, 2);
    EXPECT_THROW(static_cast<void>(wide.crop({2, 0, std::numeric_limits<int>::max() - 1, 1})), std::out_of_range);
    wide.fill({2, 0, std::numeric_limits<int>::max() - 1, 1}, math::Color::white());
    EXPECT_EQ(wide.getPixel(7, 0), math::Color::white());
    EXPECT_EQ(wide.getPixel(1, 0), math::Color::transparent());

    graphics::Image sheet(10, 10);
    sheet.fill({3, 3, 4, 4}, red);
    sheet.setPixel(6, 6, blue);
    sheet.extrude({3, 3, 4, 4}, 2);
    EXPECT_EQ(sheet.getPixel(1, 3), red);
    EXPECT_EQ(sheet.getPixel(8, 8), blue);
    EXPECT_EQ(sheet.getPixel(0, 0), math::Color::transparent());
    EXPECT_EQ(sheet.getVisibleArea(), (graphics::Image::Area{1, 1, 8, 8}));
    EXPECT_EQ(graphics::Image(3, 3).getVisibleArea(), graphics::Image::Area{});
}

// The bytes of an area cross in one pass, row after row from the top, and an area outside the image or bytes of another length are refused before a byte moves.
TEST(ImageTest, ReadsAndWritesThePixelsOfAnAreaInOnePass) {
    graphics::Image image(4, 3);
    const std::vector<std::uint8_t> block{1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16};
    image.writePixels({1, 1, 2, 2}, block);
    EXPECT_EQ(image.getPixel(0, 1), math::Color::transparent());

    std::vector<std::uint8_t> read(16);
    image.readPixels({1, 1, 2, 2}, read);
    EXPECT_EQ(read, block);
    std::vector<std::uint8_t> row(16);
    image.readPixels({0, 1, 4, 1}, row);
    EXPECT_EQ((std::vector<std::uint8_t>(row.begin() + 4, row.begin() + 12)), (std::vector<std::uint8_t>{1, 2, 3, 4, 5, 6, 7, 8}));

    EXPECT_THROW(image.readPixels({3, 2, 2, 1}, std::span<std::uint8_t>(read).first(8)), std::out_of_range);
    EXPECT_THROW(image.writePixels({0, 0, 2, 2}, std::span<const std::uint8_t>(block).first(12)), std::invalid_argument);
    EXPECT_EQ(image.getPixel(0, 0), math::Color::transparent());
    EXPECT_THROW(graphics::Image(2, 2, std::vector<std::uint8_t>(12)), std::invalid_argument);
}

// Every photo and every texture of a model passes here as it loads, so an image without a transparent pixel takes no memory for it.
TEST(ImageTest, BleedsAnOpaqueImageWithoutMemory) {
    graphics::Image photo(256, 256, math::Color::fromHex(0xFF336699U));
    const std::vector<std::uint8_t> before(photo.getPixels().begin(), photo.getPixels().end());
    const test::AllocationTracker allocations;
    photo.bleed();
    EXPECT_EQ(allocations.getAllocations(), 0U);
    EXPECT_TRUE(std::ranges::equal(photo.getPixels(), before));
}

TEST(ImageTest, BleedsIntoAHoleFromEverySide) {
    graphics::Image frame(9, 9, math::Color::fromHex(0xFF336699U));
    frame.fill({2, 2, 5, 5}, math::Color::fromRgba8(0, 0, 0, 0));
    frame.bleed();
    const std::span<const std::uint8_t> pixels = frame.getPixels();
    for (std::size_t row = 0; row < 9; ++row) {
        for (std::size_t column = 0; column < 9; ++column) {
            const std::size_t place = (row * 9 + column) * 4;
            const bool hole = row >= 2 && row < 7 && column >= 2 && column < 7;
            EXPECT_EQ(pixels[place], 0x33) << column << ", " << row;
            EXPECT_EQ(pixels[place + 2], 0x99) << column << ", " << row;
            EXPECT_EQ(pixels[place + 3], hole ? 0 : 255) << column << ", " << row;
        }
    }
}

TEST(ImageTest, BleedsColorsIntoTransparentPixelsAndHalvesByAlpha) {
    graphics::Image image(6, 1);
    image.setPixel(0, 0, math::Color::fromHex(0xFFFF0000U));
    image.setPixel(5, 0, math::Color::fromHex(0xFF0000FFU));
    image.bleed();
    EXPECT_EQ(image.getPixels()[4 * 1 + 0], 255);
    EXPECT_EQ(image.getPixels()[4 * 1 + 3], 0);
    EXPECT_EQ(image.getPixels()[4 * 4 + 2], 255);
    EXPECT_EQ(image.getPixels()[4 * 4 + 3], 0);

    // Bleeding reaches a few pixels around what shows.
    graphics::Image strip(12, 1, math::Color::fromRgba8(0, 0, 0, 0));
    strip.setPixel(0, 0, math::Color::fromHex(0xFFFFFFFFU));
    strip.bleed();
    EXPECT_EQ(strip.getPixels()[4 * graphics::Image::kBleedReach], 255);
    EXPECT_EQ(strip.getPixels()[4 * (graphics::Image::kBleedReach + 1)], 0);

    // A pixel that shows keeps its color in the smaller level, whatever color its transparent neighbors hold.
    graphics::Image pair(2, 2, math::Color::fromRgba8(255, 255, 255, 0));
    pair.setPixel(0, 0, math::Color::fromHex(0xFFFF0000U));
    const graphics::Image half = pair.halved();
    EXPECT_EQ(half.getWidth(), 1);
    EXPECT_EQ(half.getPixels()[0], 255);
    EXPECT_EQ(half.getPixels()[1], 0);
    EXPECT_EQ(half.getPixels()[3], 64);

    graphics::Image square(16, 4);
    square.buildMipmaps();
    ASSERT_EQ(square.getMipmaps().size(), 4U);
    EXPECT_EQ(square.getMipmaps()[1].getWidth(), 4);
    EXPECT_EQ(square.getMipmaps()[3].getWidth(), 1);
    EXPECT_EQ(square.getMipmaps()[3].getHeight(), 1);
    square.setPixel(0, 0, math::Color::white());
    EXPECT_TRUE(square.getMipmaps().empty());

    // Decoding for a linear texture bleeds, and decoding for mipmaps makes them.
    const std::vector<std::uint8_t> png = test::TestFiles::pngImage(4, 4, 0xFFFF0000U);
    EXPECT_EQ(graphics::TextureImage::decode(png, {.mipmaps = true}, gpu::Device::Capabilities{}, graphics::ImageDecoders{}).getImage().getMipmaps().size(), 2U);
}

// An owner hands what a renderer made to the graveyard of the device, once, when it goes, and a moved owner hands it over only from its new place, while the device destroys it at the end of the frame.
TEST(DeviceTest, OwnsTheObjectsThatRenderersMake) {
    core::JobSystem jobs([](const std::string& error) { ADD_FAILURE() << error; });
    graphics::Device device(std::make_unique<gpu::NullDevice>(), jobs);
    gpu::Device& gpu = device.getGpu();
    std::vector<gpu::Device::Pool> pools;
    // clang-format off
    const auto buffers = [&]() {
        gpu.readPools(pools);
        return std::ranges::find(pools, std::string_view("buffers"), &gpu::Device::Pool::name)->used;
    };
    // clang-format on
    const int before = buffers();
    {
        graphics::GpuObject<gpu::Device::Buffer> first = device.own(gpu.makeBuffer({.size = 64, .usage = {.vertex = true}, .update = gpu::Device::BufferUpdate::Dynamic}));
        graphics::GpuObject<gpu::Device::Buffer> second = std::move(first);
        EXPECT_FALSE(first.isValid());
        EXPECT_TRUE(second.isValid());
        device.collectGarbage();
        EXPECT_EQ(buffers(), before + 1);
    }

    EXPECT_EQ(buffers(), before + 1);
    device.collectGarbage();
    EXPECT_EQ(buffers(), before);
}

// A texture that a renderer keeps for the frame outlives its last handle until the frame ends, and goes then.
TEST(DeviceTest, KeepsTexturesForTheFrameThatDrawsThem) {
    core::JobSystem jobs([](const std::string& error) { ADD_FAILURE() << error; });
    graphics::Device device(std::make_unique<gpu::NullDevice>(), jobs);
    graphics::Texture texture = device.createTexture(2, 2, math::Color::white());
    const std::weak_ptr<graphics::TextureResource> watched = texture.getResource();
    device.retain(texture);
    device.retain(texture);
    texture = {};
    EXPECT_FALSE(watched.expired());

    device.collectGarbage();
    EXPECT_TRUE(watched.expired());
}

TEST(DeviceTest, MakesTexturesWithMipmaps) {
    test::EngineFixture fixture;
    graphics::Device& device = fixture.engine().getGraphics();
    const graphics::Texture made = device.createTexture(graphics::Image(32, 8), {.filter = graphics::Texture::Filter::Linear, .mipmaps = true});
    EXPECT_TRUE(made.getOptions().hasMipmaps());
    graphics::Image decoded(16, 16);
    decoded.buildMipmaps();
    EXPECT_EQ(device.createTexture(decoded, {.mipmaps = true}).getWidth(), 16);
    device.replaceTexture(made, graphics::Image(4, 4));
    EXPECT_EQ(made.getWidth(), 4);
    EXPECT_EQ(device.createTexture(graphics::Image(1, 1), {.mipmaps = true}).getWidth(), 1);
    EXPECT_EQ(device.createDynamicTexture(graphics::Image(4, 4), {.mipmaps = true}).getMipLevels(), 3);
}

// The image that a texture gives up takes its views along, so a view that stayed on it would end the next frame that reads it.
TEST(DeviceTest, ViewsFollowTheImageOfTheirTexture) {
    test::EngineFixture fixture;
    graphics::Device& device = fixture.engine().getGraphics();
    const graphics::Texture picture = device.createTexture(graphics::Image(8, 8), {.mipmaps = true});
    const graphics::Texture whole = device.createView(picture, {.mipLevels = 4});
    const graphics::Texture video = device.createDynamicTexture(graphics::Image(2, 2));
    const graphics::Texture shown = device.createView(video, {});

    device.replaceTexture(picture, graphics::Image(4, 4));
    device.replaceTexture(video, {.kind = gpu::FrameKind::HardwareBuffer, .handle = 1, .width = 6, .height = 2, .release = []() {}});
    device.collectGarbage();
    EXPECT_EQ(whole.getMipLevels(), 3);
    EXPECT_EQ(shown.getWidth(), 6);

    int reads = 0;
    for (const graphics::Texture& view : {whole, shown}) {
        // clang-format off
        device.readTexture(view, {}, [&reads](const core::Result<graphics::Image>& read) {
            EXPECT_TRUE(read.isOk());
            ++reads;
        });
        // clang-format on
    }

    EXPECT_TRUE(fixture.frameUntil([&reads] { return reads == 2; }));

    device.setTextureLabel(picture, "textures/ship.png");
    const graphics::Texture small = device.createView(picture, {.mipLevel = 2});
    try {
        device.replaceTexture(picture, graphics::Image(2, 2));
        ADD_FAILURE() << "The new image holds nothing of the view.";
    } catch (const std::invalid_argument& error) {
        EXPECT_STREQ(error.what(), "The view of the texture \"textures/ship.png\" from its mip level 2 shows nothing of the new image, which has 2 mip levels, counted from 0. Let go of the view first, or bring an image with more mip levels.");
    }

    EXPECT_EQ(picture.getWidth(), 4);
}

// Plugins of every language read the device through `haylen.gpu.Device`, which answers what the device of the engine answers, and the headless device has no capture tool.
TEST(DeviceTest, AnswersThroughTheServiceOfTheContract) {
    test::EngineFixture fixture;
    const gpu::Device& gpu = fixture.engine().getGraphics().getGpu();
    const gpu::DeviceClient client = fixture.engine().getClient<gpu::DeviceClient>();
    EXPECT_EQ(client.getApi(), gpu.getApi());
    EXPECT_EQ(client.getLanguage(), gpu.getLanguage());
    EXPECT_EQ(client.getCapabilities().maxTextureSize, gpu.getCapabilities().maxTextureSize);
    EXPECT_EQ(client.getCapabilities().maxUniformBlockSize, gpu.getCapabilities().maxUniformBlockSize);
    EXPECT_THROW(static_cast<void>(client.getCaptureTool()), core::ContractError);
}

// No GPU generates the smaller levels of compressed blocks, so a compressed file that brings its largest level alone draws with that level, whatever the options ask for, while the same levels without a file still have to bring them all.
TEST(DeviceTest, DrawsACompressedFileOfOneLevelWithThatLevel) {
    using Format = gpu::Device::PixelFormat;
    gpu::Device::Capabilities capabilities = gpu::NullDevice::getDefaultCapabilities();
    capabilities.getFormat(Format::Astc4x4) = {.sample = true, .filter = true};
    core::JobSystem jobs([](const std::string& error) { ADD_FAILURE() << error; });
    graphics::Device device(std::make_unique<gpu::NullDevice>(gpu::Language::Wgsl, capabilities), jobs);
    const graphics::Texture::Options asked{.filter = graphics::Texture::Filter::Linear, .mipmaps = true, .anisotropy = 8};

    const std::vector<std::uint8_t> file = test::TestFiles::read(test::TestPaths::getData() / "images" / "basis-alpha-uastc.ktx2");
    const graphics::TextureImage image = graphics::TextureImage::decode(file, asked, capabilities, graphics::ImageDecoders{}, "models/lamp.ktx2");
    ASSERT_EQ(image.getFormat(), Format::Astc4x4);
    ASSERT_EQ(image.getFileLevels().size(), 1U);
    const graphics::Texture texture = device.createTexture(image, asked);
    EXPECT_EQ(texture.getMipLevels(), 1);
    EXPECT_FALSE(texture.getOptions().hasMipmaps());

    const std::array<std::span<const std::byte>, 1> levels{image.getFileLevels().front()};
    EXPECT_THROW(static_cast<void>(device.createTexture({.width = image.getWidth(), .height = image.getHeight(), .format = Format::Astc4x4, .levels = levels}, asked)), UnsupportedError);
}

// A texture made from an image keeps mipmaps by default when its filter is linear, so art drawn far below its size stays smooth, while pixel art with the nearest filter, render targets and textures that change in place keep none.
TEST(DeviceTest, KeepsMipmapsOfLinearTexturesByDefault) {
    test::EngineFixture fixture;
    graphics::Device& device = fixture.engine().getGraphics();
    constexpr graphics::Texture::Filter kLinear = graphics::Texture::Filter::Linear;
    EXPECT_TRUE(device.createTexture(graphics::Image(8, 8), {.filter = kLinear}).getOptions().hasMipmaps());
    EXPECT_TRUE(device.createTexture(graphics::Image(8, 8)).getOptions().hasMipmaps());
    EXPECT_FALSE(device.createTexture(graphics::Image(8, 8), {.filter = graphics::Texture::Filter::Nearest}).getOptions().hasMipmaps());
    EXPECT_FALSE(device.createTexture(graphics::Image(8, 8), {.filter = kLinear, .mipmaps = false}).getOptions().hasMipmaps());
    EXPECT_FALSE(device.createDynamicTexture(graphics::Image(8, 8), {.filter = kLinear}).getOptions().hasMipmaps());
    EXPECT_FALSE(device.createRenderTarget(8, 8, {.filter = kLinear}).getTexture().getOptions().hasMipmaps());

    // Decoding for a linear texture makes the smaller copies on the thread that decodes, and decoding for pixel art makes none.
    const std::vector<std::uint8_t> png = test::TestFiles::pngImage(4, 4, 0xFFFF0000U);
    EXPECT_EQ(graphics::TextureImage::decode(png, {.filter = kLinear}, gpu::Device::Capabilities{}, graphics::ImageDecoders{}).getImage().getMipmaps().size(), 2U);
    EXPECT_TRUE(graphics::TextureImage::decode(png, {.filter = graphics::Texture::Filter::Nearest}, gpu::Device::Capabilities{}, graphics::ImageDecoders{}).getImage().getMipmaps().empty());
}

// A render target asked for mipmaps keeps every smaller level, which the GPU generates after each canvas and each capture that draws into it, while a target of several colors, of which canvases draw only the first, takes none.
TEST(DeviceTest, GeneratesTheMipmapsOfARenderTargetAfterEachPass) {
    test::EngineFixture fixture;
    core::Engine& engine = fixture.engine();
    graphics::Device& device = engine.getGraphics();
    const graphics::Texture::Options smooth{.filter = graphics::Texture::Filter::Linear, .mipmaps = true};
    const graphics::RenderTarget target = device.createRenderTarget(64, 16, smooth);
    const graphics::RenderTarget plain = device.createRenderTarget(64, 16, {.filter = graphics::Texture::Filter::Linear});
    EXPECT_EQ(target.getTexture().getMipLevels(), 7);
    EXPECT_EQ(plain.getTexture().getMipLevels(), 1);
    EXPECT_GT(target.getTexture().getResource()->getBytes(), plain.getTexture().getResource()->getBytes());
    EXPECT_THROW(static_cast<void>(device.createRenderTarget(64, 16, smooth, {.colorFormats = {gpu::Device::PixelFormat::Rgba8, gpu::Device::PixelFormat::Rgba8}})), std::invalid_argument);

    // clang-format off
    static_cast<void>(test::FrameRenderer::renderOnce(fixture, [&target, &plain](core::Engine& drawing) {
        graphics2d::Renderer2D& renderer = drawing.getService<graphics2d::Renderer2D>();
        renderer.beginTarget(target, graphics2d::Camera2D{});
        renderer.drawRect({0.0F, 0.0F, 8.0F, 8.0F}, math::Color::white());
        renderer.beginTarget(plain, graphics2d::Camera2D{});
        renderer.drawRect({0.0F, 0.0F, 8.0F, 8.0F}, math::Color::white());
        drawing.getFrameComposer().beginCapture(target);
        renderer.beginScreen();
        renderer.drawRect({0.0F, 0.0F, 8.0F, 8.0F}, math::Color::white());
        drawing.getFrameComposer().endCapture();
    }));
    // clang-format on
    ASSERT_EQ(engine.getError(), nullptr);
    EXPECT_EQ(fixture.device().getGpu().getLastFrame().mipmapGenerations, 2);
}

// A texture holds colors of sRGB in the formats of images and of sRGB, and values as they are in the other formats, unless its options say otherwise, while an image of Display P3 becomes half floats of sRGB and only an image takes that color space.
TEST(DeviceTest, SettlesTheColorSpaceOfEachTexture) {
    test::EngineFixture fixture;
    graphics::Device& device = fixture.engine().getGraphics();
    using ColorSpace = graphics::Texture::ColorSpace;
    const std::array<std::byte, 8> half{};
    const std::array<std::span<const std::byte>, 1> halves{half};
    const std::array<std::byte, 4> byte{};
    const std::array<std::span<const std::byte>, 1> bytes{byte};

    const graphics::Texture image = device.createTexture(graphics::Image(2, 2));
    EXPECT_EQ(image.getColorSpace(), ColorSpace::Srgb);
    EXPECT_TRUE(image.isSampledEncoded());
    const graphics::Texture data = device.createTexture(graphics::Image(2, 2), {.colorSpace = ColorSpace::Linear});
    EXPECT_EQ(data.getColorSpace(), ColorSpace::Linear);
    EXPECT_FALSE(data.isSampledEncoded());
    const graphics::Texture floats = device.createTexture({.width = 1, .height = 1, .format = gpu::Device::PixelFormat::Rgba16Float, .levels = halves});
    EXPECT_EQ(floats.getColorSpace(), ColorSpace::Linear);
    const graphics::Texture decoding = device.createTexture({.width = 1, .height = 1, .format = gpu::Device::PixelFormat::Rgba8Srgb, .levels = bytes});
    EXPECT_EQ(decoding.getColorSpace(), ColorSpace::Srgb);
    EXPECT_FALSE(decoding.isSampledEncoded());
    EXPECT_EQ(device.createRenderTarget(2, 2).getTexture().getColorSpace(), ColorSpace::Srgb);
    EXPECT_EQ(device.createRenderTarget(2, 2, {}, {.colorFormats = {gpu::Device::PixelFormat::Rgba16Float}}).getTexture().getColorSpace(), ColorSpace::Linear);

    // An image of Display P3 keeps its mipmaps as half floats, and holds colors of sRGB from then on, also after it reloads.
    const graphics::Texture wide = device.createTexture(graphics::Image(4, 4), {.filter = graphics::Texture::Filter::Linear, .colorSpace = ColorSpace::DisplayP3});
    EXPECT_EQ(wide.getFormat(), gpu::Device::PixelFormat::Rgba16Float);
    EXPECT_EQ(wide.getColorSpace(), ColorSpace::Srgb);
    EXPECT_TRUE(wide.isSampledEncoded());
    EXPECT_EQ(wide.getMipLevels(), 3);
    device.replaceTexture(wide, graphics::TextureImage::prepare(graphics::Image(8, 8), {.filter = graphics::Texture::Filter::Linear, .colorSpace = ColorSpace::DisplayP3}));
    EXPECT_EQ(wide.getWidth(), 8);
    EXPECT_EQ(wide.getFormat(), gpu::Device::PixelFormat::Rgba16Float);
    EXPECT_EQ(wide.getMipLevels(), 4);
    EXPECT_EQ(device.createTexture(graphics::Image(1, 1), {.filter = graphics::Texture::Filter::Linear, .colorSpace = ColorSpace::DisplayP3}).getMipLevels(), 1);

    // clang-format off
    const auto refuses = [](const auto& make, std::string_view sentence) {
        try {
            make();
            ADD_FAILURE() << "The texture was made.";
        } catch (const std::invalid_argument& error) {
            EXPECT_NE(std::string_view(error.what()).find(sentence), std::string_view::npos) << error.what();
        }
    };
    // clang-format on
    refuses([&] { static_cast<void>(device.createDynamicTexture(graphics::Image(2, 2), {.colorSpace = ColorSpace::DisplayP3})); }, "Only a texture made from an image takes the color space \"displayP3\"");
    refuses([&] { static_cast<void>(device.createRenderTarget(2, 2, {.colorSpace = ColorSpace::DisplayP3})); }, "Only a texture made from an image takes the color space \"displayP3\"");
    refuses([&] { static_cast<void>(device.createTexture({.width = 1, .height = 1, .format = gpu::Device::PixelFormat::Rgba8Srgb, .levels = bytes}, {.colorSpace = ColorSpace::Linear})); }, "A texture in the format \"rgba8Srgb\" holds colors of sRGB that the GPU decodes as it samples them, so it takes the color space \"srgb\", not \"linear\".");
    refuses([&] { device.replaceTexture(device.createDynamicTexture(graphics::Image(2, 2)), graphics::TextureImage::prepare(graphics::Image(2, 2), {.colorSpace = ColorSpace::DisplayP3})); }, "A dynamic texture changes its pixels in place, so it takes no image of half floats.");
    refuses([&] { device.replaceTexture(wide, graphics::TextureImage::prepare(graphics::Image(8, 8), {.mipmaps = false, .colorSpace = ColorSpace::DisplayP3})); }, "The image of half floats was prepared without the mipmaps that the texture keeps. Prepare it with the options of the texture.");

    // Samplers know nothing of color spaces, so textures that differ only by them share one.
    EXPECT_EQ(image.getResource()->getSampler().id, data.getResource()->getSampler().id);
}

// A render target holds a texture for each of its colors, the samples that resolve into them, and a depth that it keeps as a texture or as an attachment alone, and the samples and the depth of a memoryless target take no memory on a device whose tiles hold them.
TEST(DeviceTest, MakesRenderTargetsOfSeveralColorsADepthAndSamples) {
    core::JobSystem jobs([](const std::string& error) { ADD_FAILURE() << error; });
    graphics::Device device(std::make_unique<gpu::NullDevice>(), jobs);
    const graphics::RenderTarget plain = device.createRenderTarget(8, 4);
    EXPECT_EQ(plain.getColorCount(), 1U);
    EXPECT_EQ(plain.getOptions().sampleCount, 1);
    EXPECT_FALSE(plain.getDepthTexture().isValid());

    const graphics::RenderTarget scene = device.createRenderTarget(8, 4, {.filter = graphics::Texture::Filter::Linear}, {.colorFormats = {gpu::Device::PixelFormat::Rgba16Float, gpu::Device::PixelFormat::Rgba8}, .depthFormat = gpu::Device::PixelFormat::Depth32Float, .sampleCount = 4, .depthTexture = true, .depthResolve = gpu::Device::DepthResolve::Max});
    ASSERT_EQ(scene.getColorCount(), 2U);
    EXPECT_EQ(scene.getTexture(0).getFormat(), gpu::Device::PixelFormat::Rgba16Float);
    EXPECT_EQ(scene.getTexture(1).getFormat(), gpu::Device::PixelFormat::Rgba8);
    EXPECT_EQ(scene.getTexture(1).getOptions().filter, graphics::Texture::Filter::Linear);
    ASSERT_TRUE(scene.getDepthTexture().isValid());
    EXPECT_EQ(scene.getDepthTexture().getFormat(), gpu::Device::PixelFormat::Depth32Float);
    EXPECT_EQ(scene.getDepthTexture().getOptions().filter, graphics::Texture::Filter::Nearest);
    EXPECT_THROW(static_cast<void>(scene.getTexture(2)), std::out_of_range);

    const std::size_t color = 8 * 4 * 8;
    const std::size_t samples = (8 * 4 * 8 * 4) + (8 * 4 * 4 * 4);
    const graphics::RenderTarget kept = device.createRenderTarget(8, 4, {}, {.colorFormats = {gpu::Device::PixelFormat::Rgba16Float}, .depthFormat = gpu::Device::PixelFormat::Depth32Float, .sampleCount = 4});
    EXPECT_EQ(kept.getTexture().getResource()->getBytes(), color + samples);
    const graphics::RenderTarget memoryless = device.createRenderTarget(8, 4, {}, {.colorFormats = {gpu::Device::PixelFormat::Rgba16Float}, .depthFormat = gpu::Device::PixelFormat::Depth32Float, .sampleCount = 4, .memoryless = true});
    EXPECT_EQ(memoryless.getTexture().getResource()->getBytes(), color);
}

// A render target refuses what the device cannot draw, with a sentence that names the format, the samples or the depth resolve and the graphics API.
TEST(DeviceTest, RefusesRenderTargetsThatTheDeviceCannotDraw) {
    gpu::Device::Capabilities capabilities = gpu::NullDevice::getDefaultCapabilities();
    capabilities.depthResolves = 1U << static_cast<unsigned>(gpu::Device::DepthResolve::Min);
    core::JobSystem jobs([](const std::string& error) { ADD_FAILURE() << error; });
    graphics::Device device(std::make_unique<gpu::NullDevice>(gpu::Language::None, capabilities, gpu::Api::Direct3D12), jobs);
    // clang-format off
    const auto refusal = [&device](const graphics::RenderTarget::Options& attachments) {
        try {
            static_cast<void>(device.createRenderTarget(4, 4, {}, attachments));
        } catch (const std::invalid_argument& error) {
            return std::string(error.what());
        }

        return std::string("made");
    };
    // clang-format on

    EXPECT_EQ(refusal({.colorFormats = {}}), "A render target has from 1 to 4 colors, not 0.");
    EXPECT_EQ(refusal({.colorFormats = std::vector<gpu::Device::PixelFormat>(5, gpu::Device::PixelFormat::Rgba8)}), "A render target has from 1 to 4 colors, not 5.");
    EXPECT_EQ(refusal({.sampleCount = 3}), "The samples of a render target are a power of two from 1, not 3.");
    EXPECT_EQ(refusal({.colorFormats = {gpu::Device::PixelFormat::Bc7}}), "The graphics API \"direct3D12\" of this device draws into no color of the format \"bc7\". Make the render target in a format whose \"render\" its format support holds.");
    EXPECT_EQ(refusal({.colorFormats = {gpu::Device::PixelFormat::Rgba32Float}}), "The graphics API \"direct3D12\" of this device samples the format \"rgba32Float\" only without filtering, and the textures of a render target filter. Make the render target in a format that the device filters, as its format support tells.");
    EXPECT_EQ(refusal({.colorFormats = {gpu::Device::PixelFormat::Rgba8, gpu::Device::PixelFormat::R32Float}, .sampleCount = 4}), "The graphics API \"direct3D12\" of this device samples the format \"r32Float\" only without filtering, and the textures of a render target filter. Make the render target in a format that the device filters, as its format support tells.");
    EXPECT_EQ(refusal({.sampleCount = 128}), "The graphics API \"direct3D12\" of this device takes no 128 samples of the format \"rgba8\". Use one of the \"sampleCounts\" of its format support.");
    EXPECT_EQ(refusal({.depthFormat = gpu::Device::PixelFormat::Rgba8}), "The graphics API \"direct3D12\" of this device draws into no depth of the format \"rgba8\". Name a depth format whose \"render\" its format support holds.");
    EXPECT_EQ(refusal({.depthTexture = true}), "A render target keeps a depth texture only with a \"depthFormat\".");
    EXPECT_EQ(refusal({.depthFormat = gpu::Device::PixelFormat::Depth24Stencil8, .sampleCount = 4, .depthTexture = true, .depthResolve = gpu::Device::DepthResolve::Min}), "A render target of several samples keeps a depth texture only of a depth format without stencil, which \"depth24Stencil8\" has.");
    EXPECT_EQ(refusal({.depthFormat = gpu::Device::PixelFormat::Depth16, .sampleCount = 4, .depthTexture = true}), "The graphics API \"direct3D12\" of this device resolves no depth by \"sampleZero\". Name a \"depthResolve\" of the \"depthResolves\" of \"graphics.capabilities()\", or keep no depth texture.");
    EXPECT_EQ(refusal({.depthFormat = gpu::Device::PixelFormat::Depth16, .sampleCount = 4, .depthTexture = true, .depthResolve = gpu::Device::DepthResolve::Min}), "made");
    EXPECT_EQ(refusal({.depthFormat = gpu::Device::PixelFormat::Depth24Stencil8, .sampleCount = 4}), "made");
}

TEST(ImageTest, TurnsRenderedPixelsIntoStraightColorsAndPngFiles) {
    // Two rows of one pixel each, the top row first: a red at half alpha, premultiplied, over an opaque blue.
    const graphics::Image image = graphics::Image::fromRendered({128, 0, 0, 128, 0, 0, 255, 255}, 1, 2);
    EXPECT_EQ(image.getPixel(0, 0), math::Color::fromRgba8(255, 0, 0, 128));
    EXPECT_EQ(image.getPixel(0, 1), math::Color::fromRgba8(0, 0, 255, 255));
    EXPECT_EQ(graphics::Image::fromRendered({10, 20, 30, 0}, 1, 1).getPixel(0, 0), math::Color::fromRgba8(10, 20, 30, 0));

    graphics::Image picture(5, 3, math::Color::fromHex(0x99FF3366U));
    picture.setPixel(4, 2, math::Color::fromRgba8(1, 2, 3, 4));
    const graphics::Image decoded = graphics::Image::decode(picture.encodePng());
    EXPECT_EQ(decoded.getWidth(), 5);
    EXPECT_EQ(decoded.getPixel(4, 2), math::Color::fromRgba8(1, 2, 3, 4));
    EXPECT_EQ(decoded.getPixel(0, 0), picture.getPixel(0, 0));
    EXPECT_THROW(static_cast<void>(graphics::Image().encodePng()), std::invalid_argument);
}

// A JPEG file loses the alpha of the pixels and keeps their colors within the loss of its quality, and a lower quality makes a smaller file.
TEST(ImageTest, EncodesJpegFilesOfAQuality) {
    graphics::Image picture(64, 48);
    for (int y = 0; y < 48; ++y) {
        for (int x = 0; x < 64; ++x) {
            picture.setPixel(x, y, math::Color::fromRgba8(static_cast<std::uint8_t>(200 - 2 * x), static_cast<std::uint8_t>(40 + y), static_cast<std::uint8_t>(30 + 2 * x), static_cast<std::uint8_t>(255 - y)));
        }
    }

    const std::vector<std::uint8_t> best = picture.encodeJpeg(graphics::Image::kBestJpegQuality);
    const graphics::Image decoded = graphics::Image::decode(best);
    ASSERT_EQ(decoded.getWidth(), 64);
    ASSERT_EQ(decoded.getHeight(), 48);
    for (const auto& [x, y] : {std::pair{0, 0}, std::pair{31, 20}, std::pair{63, 47}}) {
        const math::Color expected = picture.getPixel(x, y);
        const math::Color found = decoded.getPixel(x, y);
        EXPECT_NEAR(found.r, expected.r, 0.02F);
        EXPECT_NEAR(found.g, expected.g, 0.02F);
        EXPECT_NEAR(found.b, expected.b, 0.02F);
        EXPECT_FLOAT_EQ(found.a, 1.0F);
    }

    EXPECT_LT(picture.encodeJpeg(20).size(), best.size());
    EXPECT_THROW(static_cast<void>(picture.encodeJpeg(0)), std::invalid_argument);
    EXPECT_THROW(static_cast<void>(graphics::Image().encodeJpeg()), std::invalid_argument);
}

// A read starts its copy after the frame that asks for it and reaches its callback in a later frame, and the engine captures whole frames the same way.
TEST(DeviceTest, ReadsRenderTargetsAndCapturesTheScreenInLaterFrames) {
    test::EngineFixture fixture;
    graphics::Device& device = fixture.engine().getGraphics();
    const graphics::RenderTarget target = device.createRenderTarget(8, 4);
    std::optional<graphics::Image> read;
    std::optional<graphics::Image> screen;
    device.readTarget(target, [&read](core::Result<graphics::Image> image) { read = std::move(image).getValue(); });
    fixture.engine().captureScreen([&screen](core::Result<graphics::Image> image) { screen = std::move(image).getValue(); });
    EXPECT_EQ(device.getPendingReadCount(), 1U);
    ASSERT_TRUE(fixture.frameUntil([&read, &screen] { return read.has_value() && screen.has_value(); }));
    EXPECT_EQ(read->getWidth(), 8);
    EXPECT_EQ(read->getHeight(), 4);
    const math::Vec2 pixels = fixture.engine().getService<graphics::Viewport>().getPixelRect().getSize();
    EXPECT_EQ(screen->getWidth(), static_cast<int>(pixels.x));
    EXPECT_EQ(screen->getHeight(), static_cast<int>(pixels.y));
    EXPECT_EQ(device.getPendingReadCount(), 0U);
    EXPECT_THROW(device.readTarget({}, [](core::Result<graphics::Image>) {}), std::invalid_argument);

    device.readTarget(target, [](core::Result<graphics::Image>) { FAIL() << "A cancelled read reached its callback."; });
    device.cancelReads();
    fixture.frames(2);

    // A read whose owner ended before it finished never reaches its callback.
    core::LifetimeSource owner;
    device.readTarget(target, [](core::Result<graphics::Image>) { FAIL() << "A read reached an owner that ended."; }, owner.getLifetime());
    owner.end();
    fixture.frames(3);
    EXPECT_EQ(device.getPendingReadCount(), 0U);
}

// A read of the light of a render target of half floats reaches its callback in a later frame with four floats a pixel, which the headless device hands over as zeros, and a read of no target fails at once.
TEST(DeviceTest, ReadsTheLightOfRenderTargetsAsFloatsInLaterFrames) {
    test::EngineFixture fixture;
    graphics::Device& device = fixture.engine().getGraphics();
    const graphics::RenderTarget target = device.createRenderTarget(8, 4, {}, {.colorFormats = {gpu::Device::PixelFormat::Rgba16Float}});
    std::optional<graphics::Device::TargetLight> read;
    device.readTargetLight(target, [&read](core::Result<graphics::Device::TargetLight> light) { read = std::move(light).getValue(); });
    EXPECT_EQ(device.getPendingReadCount(), 1U);
    ASSERT_TRUE(fixture.frameUntil([&read] { return read.has_value(); }));
    EXPECT_EQ(read->width, 8);
    EXPECT_EQ(read->height, 4);
    EXPECT_EQ(read->values, std::vector<float>(8U * 4U * 4U, 0.0F));
    EXPECT_THROW(device.readTargetLight({}, [](core::Result<graphics::Device::TargetLight>) {}), std::invalid_argument);
}

// A layer of a texture of any kind reads back in a later frame through a target that the frame draws, with the size of its mip level, and the light of a format of floats through a target of four colors, which the headless device hands over as zeros. A read that names no level or layer of the texture fails at once.
TEST(DeviceTest, ReadsTheLayersOfTexturesInLaterFrames) {
    test::EngineFixture fixture;
    graphics::Device& device = fixture.engine().getGraphics();
    const graphics::Texture cube = device.createTexture(graphics::Device::TextureData{.type = gpu::Device::TextureType::Cube, .width = 8, .height = 8, .layers = 6}, math::Color::white(), {.mipmaps = true});
    const std::vector<std::byte> halves(std::size_t{4} * 2U * 4U * 8U);
    const std::array<std::span<const std::byte>, 1> slices{halves};
    const graphics::Texture volume = device.createTexture(graphics::Device::TextureData{.type = gpu::Device::TextureType::Volume, .width = 4, .height = 2, .depth = 4, .format = gpu::Device::PixelFormat::Rgba16Float, .levels = slices});
    std::optional<graphics::Image> face;
    std::optional<graphics::Device::TargetLight> slice;
    device.readTexture(cube, {.mipLevel = 1, .layer = 5}, [&face](core::Result<graphics::Image> image) { face = std::move(image).getValue(); });
    device.readTextureLight(volume, {.layer = 3}, [&slice](core::Result<graphics::Device::TargetLight> light) { slice = std::move(light).getValue(); });
    EXPECT_EQ(device.getPendingReadCount(), 2U);
    ASSERT_TRUE(fixture.frameUntil([&face, &slice] { return face.has_value() && slice.has_value(); }));
    EXPECT_EQ(face->getWidth(), 4);
    EXPECT_EQ(face->getHeight(), 4);
    EXPECT_EQ(slice->width, 4);
    EXPECT_EQ(slice->height, 2);
    EXPECT_EQ(slice->values, std::vector<float>(4U * 2U * 4U, 0.0F));
    EXPECT_EQ(device.getPendingReadCount(), 0U);

    const auto refuse = [](core::Result<graphics::Image>) { FAIL() << "A refused read reached its callback."; };
    EXPECT_THROW(device.readTexture({}, {}, refuse), std::invalid_argument);
    EXPECT_THROW(device.readTexture(cube, {.mipLevel = 4}, refuse), std::invalid_argument);
    EXPECT_THROW(device.readTexture(cube, {.layer = 6}, refuse), std::invalid_argument);
    EXPECT_THROW(device.readTexture(volume, {.layer = 4}, refuse), std::invalid_argument);
    const graphics::RenderTarget depth = device.createRenderTarget(4, 4, {}, {.depthFormat = gpu::Device::PixelFormat::Depth32Float, .depthTexture = true});
    EXPECT_THROW(device.readTexture(depth.getDepthTexture(), {}, refuse), std::invalid_argument);

    // A read that is cancelled before the frame draws it never reaches its callback.
    device.readTexture(cube, {}, refuse);
    device.cancelReads();
    EXPECT_EQ(device.getPendingReadCount(), 0U);
    fixture.frames(3);
}

// A compressed format that the device does not sample makes no texture, and the sentence names the format and the graphics API, while a format it samples reaches the GPU device as its levels are.
TEST(DeviceTest, RefusesATextureInAFormatThatTheDeviceDoesNotSample) {
    gpu::Device::Capabilities capabilities = gpu::NullDevice::getDefaultCapabilities();
    capabilities.getFormat(gpu::Device::PixelFormat::Astc4x4).sample = false;
    core::JobSystem jobs([](const std::string& error) { ADD_FAILURE() << error; });
    graphics::Device device(std::make_unique<gpu::NullDevice>(gpu::Language::None, capabilities, gpu::Api::Vulkan), jobs);
    const std::vector<std::byte> block(16);
    const std::array<std::span<const std::byte>, 1> levels{block};

    try {
        static_cast<void>(device.createTexture(graphics::Device::TextureData{.width = 4, .height = 4, .format = gpu::Device::PixelFormat::Astc4x4, .levels = levels}));
        FAIL() << "The device made a texture in a format it does not sample.";
    } catch (const std::invalid_argument& error) {
        EXPECT_STREQ(error.what(), "The graphics API \"vulkan\" of this device samples no texture of the format \"astc4x4\". Make the texture in a format that the device samples, as its format support tells.");
    }

    const graphics::Texture texture = device.createTexture(graphics::Device::TextureData{.width = 4, .height = 4, .format = gpu::Device::PixelFormat::Bc7, .levels = levels}, {.filter = graphics::Texture::Filter::Linear});
    EXPECT_EQ(texture.getFormat(), gpu::Device::PixelFormat::Bc7);
    EXPECT_FALSE(texture.getOptions().hasMipmaps());
}

// A format that the device samples only without filtering makes a texture that reads its pixels as they are, and no texture that blends them, whichever filter blends.
TEST(DeviceTest, MakesATextureThatTheDeviceDoesNotFilterOnlyWithoutABlendingFilter) {
    using Filter = graphics::Texture::Filter;
    test::EngineFixture fixture;
    graphics::Device& device = fixture.engine().getGraphics();
    const std::vector<std::byte> texels(2 * 2 * 16);
    const std::vector<std::byte> last(16);
    const std::array<std::span<const std::byte>, 2> levels{texels, last};
    const graphics::Device::TextureData data{.width = 2, .height = 2, .format = gpu::Device::PixelFormat::Rgba32Float, .levels = levels};

    EXPECT_EQ(device.createTexture(data).getFormat(), gpu::Device::PixelFormat::Rgba32Float);

    const std::array<graphics::Texture::Options, 4> blending{{{.filter = Filter::Linear}, {.minFilter = Filter::Linear}, {.mipFilter = Filter::Linear}, {.filter = Filter::Linear, .anisotropy = 4}}};
    for (const graphics::Texture::Options& options : blending) {
        try {
            static_cast<void>(device.createTexture(data, options));
            ADD_FAILURE() << "The device made a texture that filters a format it does not filter.";
        } catch (const std::invalid_argument& error) {
            EXPECT_STREQ(error.what(), "The graphics API \"none\" of this device samples the format \"rgba32Float\" only without filtering. Give the texture the filter \"nearest\", also for \"minFilter\" and \"mipFilter\", or make it in a format that the device filters, as its format support tells.");
        }
    }
}

TEST(DeviceTest, CapturesTheFramesItIsAskedForAndEndsACaptureThatStops) {
    auto made = std::make_unique<gpu::NullDevice>(gpu::Language::None, gpu::NullDevice::getDefaultCapabilities(), gpu::Api::None, gpu::CaptureTool::RenderDoc);
    gpu::NullDevice& gpu = *made;
    core::JobSystem jobs([](const std::string& error) { ADD_FAILURE() << error; });
    graphics::Device device(std::move(made), jobs);
    EXPECT_EQ(device.getCaptureSupport().tool, gpu::CaptureTool::RenderDoc);

    std::optional<std::filesystem::path> written;
    device.captureFrames(2, "captures/first", [&written](core::Result<std::filesystem::path> path) { written = std::move(path).getValue(); });
    EXPECT_TRUE(device.isCapturing());
    EXPECT_THROW(device.captureFrames(1, "captures/second", [](core::Result<std::filesystem::path>) {}), std::logic_error);
    gpu.commit();
    device.processCapture();
    EXPECT_FALSE(written.has_value());
    gpu.commit();
    device.processCapture();
    EXPECT_EQ(written, std::filesystem::path("captures/first.capture"));
    EXPECT_FALSE(device.isCapturing());
    EXPECT_EQ(gpu.getCapturedFrames(), std::vector<std::uint64_t>{2});
    EXPECT_THROW(device.captureFrames(0, "captures/none", [](core::Result<std::filesystem::path>) {}), std::invalid_argument);

    device.captureFrames(5, "captures/stopped", [](core::Result<std::filesystem::path>) { FAIL() << "A capture that stopped reached its callback."; });
    gpu.commit();
    device.cancelCapture();
    EXPECT_FALSE(device.isCapturing());
    EXPECT_EQ(gpu.getCapturedFrames(), (std::vector<std::uint64_t>{2, 1}));
    device.processCapture();
}

TEST(DeviceTest, RefusesACaptureWithoutACaptureTool) {
    core::JobSystem jobs([](const std::string& error) { ADD_FAILURE() << error; });
    graphics::Device device(std::make_unique<gpu::NullDevice>(), jobs);
    EXPECT_EQ(device.getCaptureSupport().tool, gpu::CaptureTool::None);

    try {
        device.captureFrames(1, "captures/frame", [](core::Result<std::filesystem::path>) {});
        FAIL() << "A device without a capture tool started a capture.";
    } catch (const std::runtime_error& error) {
        EXPECT_EQ(error.what(), gpu::NullDevice::kMissingCaptureTool);
    }

    EXPECT_FALSE(device.isCapturing());
}

TEST(DeviceTest, CreatesReplacesAndReleasesResources) {
    test::EngineFixture fixture;
    graphics::Device& device = fixture.engine().getGraphics();
    EXPECT_EQ(device.getApiName(), "none");
    EXPECT_EQ(device.getMaxTextureSize(), 16384);

    // The headless platform takes the limits of desktop GPUs, so strips wider than 1024 pixels, like the foam of Haylen Island, load in tests.
    EXPECT_EQ(device.createTexture(graphics::Image(3072, 4)).getWidth(), 3072);
    EXPECT_EQ(device.createRenderTarget(4096, 2048).getWidth(), 4096);

    const graphics::Texture texture = device.createTexture(graphics::Image(4, 2, math::Color::white()), {.filter = graphics::Texture::Filter::Linear, .wrapU = graphics::Texture::Wrap::Repeat, .wrapV = graphics::Texture::Wrap::Repeat, .wrapW = graphics::Texture::Wrap::Repeat});
    EXPECT_TRUE(texture.isValid());
    EXPECT_EQ(texture.getSize(), math::Vec2(4.0F, 2.0F));
    EXPECT_EQ(texture.getOptions(), (graphics::Texture::Options{.filter = graphics::Texture::Filter::Linear, .wrapU = graphics::Texture::Wrap::Repeat, .wrapV = graphics::Texture::Wrap::Repeat, .wrapW = graphics::Texture::Wrap::Repeat, .mipmaps = true, .colorSpace = graphics::Texture::ColorSpace::Srgb}));
    EXPECT_EQ(device.getAnisotropy(texture), 16);
    EXPECT_NE(texture.getId(), 0U);

    device.replaceTexture(texture, graphics::Image(8, 8));
    EXPECT_EQ(texture.getWidth(), 8);

    EXPECT_THROW(static_cast<void>(device.createTexture(graphics::Image(0, 0))), std::invalid_argument);
    EXPECT_THROW(static_cast<void>(device.createRenderTarget(1, 1 << 20)), std::invalid_argument);

    // A texture of one color checks its size before its pixels exist.
    EXPECT_EQ(device.createTexture(3, 2, math::Color::white()).getSize(), math::Vec2(3.0F, 2.0F));
    EXPECT_THROW(static_cast<void>(device.createTexture(1 << 20, 1 << 20, math::Color::white())), std::invalid_argument);
    EXPECT_THROW(static_cast<void>(device.createTexture(0, 2, math::Color::white())), std::invalid_argument);

    const graphics::RenderTarget target = device.createRenderTarget(64, 32);
    EXPECT_TRUE(target.isValid());
    EXPECT_EQ(target.getSize(), math::Vec2(64.0F, 32.0F));
    EXPECT_FALSE(graphics::RenderTarget{}.getTexture().isValid());

    const graphics::Texture empty;
    EXPECT_EQ(empty.getWidth(), 0);
    EXPECT_EQ(empty.getHeight(), 0);
    EXPECT_EQ(empty.getId(), 0U);
    EXPECT_EQ(empty.getOptions(), graphics::Texture::Options{});
    device.collectGarbage();
}

// A linear texture with mipmaps keeps the detail of its longer side when it draws much smaller along the other, such as the middle of a nine-slice squeezed into a narrow button, which only anisotropic filtering does, while pixel art and textures without mipmaps take one sample.
TEST(DeviceTest, FiltersLinearTexturesWithMipmapsAnisotropically) {
    test::EngineFixture fixture;
    graphics::Device& device = fixture.engine().getGraphics();
    const gpu::NullDevice& gpu = fixture.device().getGpu();
    const graphics::Image image(8, 8, math::Color::white());

    const graphics::Texture painted = device.createTexture(image, {.filter = graphics::Texture::Filter::Linear});
    const graphics::Texture flat = device.createTexture(image, {.filter = graphics::Texture::Filter::Linear, .mipmaps = false});
    const graphics::Texture pixels = device.createTexture(image, {.filter = graphics::Texture::Filter::Nearest});
    EXPECT_EQ(gpu.getSamplerDesc(painted.getResource()->getSampler()).maxAnisotropy, 16);
    EXPECT_EQ(gpu.getSamplerDesc(flat.getResource()->getSampler()).maxAnisotropy, 1);
    EXPECT_EQ(gpu.getSamplerDesc(pixels.getResource()->getSampler()).maxAnisotropy, 1);
}

// Dynamic textures change in place and reach the GPU once per frame, with the last pixels they received however many updates the frame made.
TEST(DeviceTest, UploadsEachChangedDynamicTextureOncePerFrame) {
    test::EngineFixture fixture;
    graphics::Device& device = fixture.engine().getGraphics();
    const gpu::NullDevice& gpu = fixture.device().getGpu();

    // The first frame sends the atlases of the default font and of the UI.
    fixture.frames(1);
    const graphics::Texture atlas = device.createDynamicDistanceTexture(4, 2, std::vector<std::uint16_t>(8, 0), {.filter = graphics::Texture::Filter::Linear});
    const graphics::Texture image = device.createDynamicTexture(2, 2, math::Color::white());
    const std::uint64_t atlasImage = atlas.getResource()->getImage().id;
    EXPECT_EQ(atlas.getOptions().filter, graphics::Texture::Filter::Linear);
    EXPECT_EQ(image.getSize(), math::Vec2(2.0F, 2.0F));

    // The first pixels wait for the next frame like any later change.
    fixture.frames(1);
    EXPECT_EQ(gpu.getLastFrame().imageWrites, 2);
    EXPECT_EQ(gpu.getLastFrame().imageWriteBytes, 16U + 16U);

    for (std::uint8_t glyph = 1; glyph <= 12; ++glyph) {
        device.updateTexture(atlas, std::vector<std::uint8_t>(16, glyph));
    }

    fixture.frames(1);
    EXPECT_EQ(gpu.getLastFrame().imageWrites, 1);
    EXPECT_EQ(gpu.getLastFrame().imageWriteBytes, 16U);
    EXPECT_EQ(fixture.engine().getFrameComposer().getStats().uploadedBytes, 16U);
    EXPECT_EQ(atlas.getResource()->getImage().id, atlasImage);

    fixture.frames(1);
    EXPECT_EQ(gpu.getLastFrame().imageWrites, 0);

    // A dynamic texture that takes a new size keeps its handle and stays dynamic, and its new pixels wait for the next frame.
    device.replaceTexture(image, graphics::Image(3, 1, math::Color::white()));
    EXPECT_EQ(image.getSize(), math::Vec2(3.0F, 1.0F));
    fixture.frames(1);
    EXPECT_EQ(gpu.getLastFrame().imageWriteBytes, 12U);
    device.updateTexture(image, std::vector<std::uint8_t>(12, 7));
    fixture.frames(1);
    EXPECT_EQ(gpu.getLastFrame().imageWrites, 1);
    EXPECT_EQ(gpu.getLastFrame().imageWriteBytes, 12U);

    // A texture released before the upload is skipped.
    graphics::Texture temporary = device.createDynamicTexture(graphics::Image(1, 1, math::Color::white()));
    temporary = {};
    std::vector<gpu::Device::ImageWrite> writes;
    EXPECT_EQ(device.gatherUploads(writes), 0U);
    EXPECT_TRUE(writes.empty());

    EXPECT_THROW(device.updateTexture(atlas, std::vector<std::uint8_t>(3)), std::invalid_argument);
    EXPECT_THROW(device.updateTexture(device.createTexture(2, 2, math::Color::white()), std::vector<std::uint8_t>(16)), std::logic_error);
    EXPECT_THROW(static_cast<void>(device.createDynamicDistanceTexture(2, 2, std::vector<std::uint16_t>(3))), std::invalid_argument);
    EXPECT_THROW(static_cast<void>(device.createDynamicTexture(1 << 20, 1 << 20, math::Color::white())), std::invalid_argument);
}

// A texture of which only a region changed keeps the pixels of that region alone and sends them, and the changes before one upload send the smallest region that holds them all, from the newest pixels.
TEST(DeviceTest, UploadsOnlyTheRegionOfADynamicTextureThatChanged) {
    test::EngineFixture fixture;
    graphics::Device& device = fixture.engine().getGraphics();
    gpu::NullDevice& gpu = fixture.device().getGpu();
    gpu.setRecordingWrites(true);
    const graphics::Texture texture = device.createDynamicTexture(4, 4, math::Color::white());
    fixture.frames(1);

    std::vector<std::uint8_t> pixels(64);
    for (std::size_t index = 0; index < pixels.size(); ++index) {
        pixels[index] = static_cast<std::uint8_t>(index);
    }

    device.updateTexture(texture, pixels, {1, 2, 2, 1});
    const std::vector<std::uint8_t> row{36, 37, 38, 39, 40, 41, 42, 43};
    fixture.frames(1);
    EXPECT_EQ(gpu.getLastFrame().imageWrites, 1);
    EXPECT_EQ(gpu.getLastFrame().imageWriteBytes, 8U);
    ASSERT_EQ(gpu.getLastWrites().size(), 1U);
    EXPECT_EQ(gpu.getLastWrites().front().region, (graphics::Device::Region{1, 2, 2, 1}));
    EXPECT_TRUE(std::ranges::equal(gpu.getLastWrites().front().pixels, std::as_bytes(std::span(row))));
    EXPECT_EQ(fixture.engine().getFrameComposer().getStats().uploadedBytes, 8U);

    device.updateTexture(texture, pixels, {0, 0, 1, 1});
    pixels[60] = 200;
    device.updateTexture(texture, pixels, {3, 3, 1, 1});
    fixture.frames(1);
    EXPECT_EQ(gpu.getLastFrame().imageWriteBytes, 64U);
    ASSERT_EQ(gpu.getLastWrites().size(), 1U);
    EXPECT_EQ(gpu.getLastWrites().front().region, (graphics::Device::Region{0, 0, 4, 4}));
    EXPECT_TRUE(std::ranges::equal(gpu.getLastWrites().front().pixels, std::as_bytes(std::span(pixels))));

    // A texture that takes a new size while a region waits sends its new pixels whole.
    device.updateTexture(texture, pixels, {2, 2, 2, 2});
    device.replaceTexture(texture, graphics::Image(2, 1, math::Color::white()));
    fixture.frames(1);
    EXPECT_EQ(gpu.getLastFrame().imageWriteBytes, 8U);
    ASSERT_EQ(gpu.getLastWrites().size(), 1U);
    EXPECT_EQ(gpu.getLastWrites().front().region, (graphics::Device::Region{0, 0, 2, 1}));

    const std::vector<std::uint8_t> small(8);
    EXPECT_THROW(device.updateTexture(texture, small, {1, 0, 2, 1}), std::invalid_argument);
    EXPECT_THROW(device.updateTexture(texture, small, {0, 0, 0, 1}), std::invalid_argument);
    EXPECT_THROW(device.updateTexture(texture, small, {-1, 0, 1, 1}), std::invalid_argument);
}

// An update that brings the pixels of its region alone never touches a pixel outside it, however the regions of one frame lie, so the writes of the frame leave the texture as the updates in their order do.
TEST(DeviceTest, UploadsRegionsFromTheirOwnPixelsAlone) {
    test::EngineFixture fixture;
    graphics::Device& device = fixture.engine().getGraphics();
    gpu::NullDevice& gpu = fixture.device().getGpu();
    gpu.setRecordingWrites(true);
    const graphics::Texture texture = device.createDynamicTexture(8, 8, math::Color::white());
    fixture.frames(1);

    constexpr std::uint8_t kUntouched = 255;
    const std::array<graphics::Device::Region, 4> regions{{{0, 0, 3, 3}, {5, 5, 2, 2}, {1, 1, 6, 5}, {2, 2, 1, 1}}};
    std::vector<std::uint8_t> expected(64, kUntouched);
    std::uint8_t value = 0;
    for (const graphics::Device::Region region : regions) {
        ++value;
        device.updateTextureRegion(texture, 0, std::vector<std::uint8_t>(static_cast<std::size_t>(region.width) * static_cast<std::size_t>(region.height) * 4, value), region);
        for (int y = region.y; y < region.y + region.height; ++y) {
            std::fill_n(expected.begin() + y * 8 + region.x, region.width, value);
        }
    }

    fixture.frames(1);
    std::vector<std::uint8_t> written(64, kUntouched);
    for (const gpu::NullDevice::WrittenRegion& write : gpu.getLastWrites()) {
        for (int index = 0; index < write.region.width * write.region.height; ++index) {
            const int x = write.region.x + index % write.region.width;
            const int y = write.region.y + index / write.region.width;
            written[static_cast<std::size_t>(y * 8 + x)] = std::to_integer<std::uint8_t>(write.pixels[static_cast<std::size_t>(index) * 4]);
        }
    }

    EXPECT_EQ(written, expected);
    EXPECT_EQ(gpu.getLastFrame().imageWriteBytes, 37U * 4U);

    // The rows of a region may lie inside wider rows, as those of a picture that a plugin cuts out of a larger one.
    const std::vector<std::uint8_t> rows{1, 1, 1, 1, 9, 9, 9, 9, 2, 2, 2, 2};
    device.updateTextureRegion(texture, 0, rows, {4, 4, 1, 2}, 8);
    fixture.frames(1);
    ASSERT_EQ(gpu.getLastWrites().size(), 1U);
    const std::array<std::uint8_t, 8> column{1, 1, 1, 1, 2, 2, 2, 2};
    EXPECT_TRUE(std::ranges::equal(gpu.getLastWrites().front().pixels, std::as_bytes(std::span(column))));
    EXPECT_THROW(device.updateTextureRegion(texture, 0, rows, {4, 4, 1, 3}, 8), std::invalid_argument);

    // A region of a texture that still waits whole takes its place in those pixels, so the texture reaches the GPU in one write.
    const graphics::Texture fresh = device.createDynamicTexture(4, 4, math::Color::white());
    device.updateTextureRegion(fresh, 0, std::vector<std::uint8_t>(4, 7), {3, 3, 1, 1});
    fixture.frames(1);
    ASSERT_EQ(gpu.getLastWrites().size(), 1U);
    ASSERT_EQ(gpu.getLastWrites().front().pixels.size(), 64U);
    EXPECT_EQ(std::to_integer<int>(gpu.getLastWrites().front().pixels.back()), 7);
    EXPECT_EQ(std::to_integer<int>(gpu.getLastWrites().front().pixels.front()), 255);
}

TEST(DeviceTest, ReportsAFullTexturePool) {
    test::EngineFixture fixture;
    graphics::Device& device = fixture.engine().getGraphics();
    const graphics::Image pixel(1, 1, math::Color::white());
    std::vector<graphics::Texture> textures;
    std::string error;
    try {
        while (textures.size() <= static_cast<std::size_t>(gpu::NullDevice::kImagePoolSize)) {
            textures.push_back(device.createTexture(pixel));
        }
    } catch (const std::runtime_error& failure) {
        error = failure.what();
    }

    EXPECT_NE(error.find("no room for another texture"), std::string::npos);
    EXPECT_LT(textures.size(), static_cast<std::size_t>(gpu::NullDevice::kImagePoolSize));

    // A replacement that finds the pool full keeps the texture it was replacing.
    EXPECT_THROW(device.replaceTexture(textures.front(), graphics::Image(2, 2, math::Color::white())), std::runtime_error);
    EXPECT_EQ(textures.front().getWidth(), 1);

    textures.clear();
    device.collectGarbage();
    EXPECT_TRUE(device.createTexture(pixel).isValid());
}

// A dynamic texture that changes every frame, such as a video, keeps its staging memory, so frames that update it allocate no more than frames that do not, and a texture that stops changing gives the memory back.
TEST(DeviceTest, UpdatesDynamicTexturesEveryFrameWithoutAllocating) {
    test::EngineFixture fixture;
    graphics::Device& device = fixture.engine().getGraphics();
    const graphics::Texture texture = device.createDynamicTexture(64, 64, math::Color::white());
    const std::vector<std::uint8_t> pixels(std::size_t{64} * 64 * 4, 128);
    // clang-format off
    const auto measure = [&](bool update) {
        const test::AllocationTracker tracker;

        for (int frame = 0; frame < 3; ++frame) {
            if (update) {
                device.updateTexture(texture, pixels);
            }

            fixture.frames(1);
        }

        return tracker.getTotal();
    };
    // clang-format on
    for (int frame = 0; frame < 3; ++frame) {
        device.updateTexture(texture, pixels);
        fixture.frames(1);
    }

    const std::size_t updated = measure(true);
    EXPECT_EQ(fixture.engine().getFrameComposer().getStats().uploadedBytes, pixels.size());
    EXPECT_EQ(updated, measure(false));

    // The frames without a change gave the staging memory back, so the next change takes it again.
    const test::AllocationTracker restaged;
    device.updateTexture(texture, pixels);
    EXPECT_GE(restaged.getLargest(), pixels.size());
}

TEST(ViewportTest, FitLetterboxesAndConvertsCoordinates) {
    graphics::Viewport viewport;
    viewport.update(math::Vec2(1920.0F, 1200.0F), math::Vec2(1920.0F, 1080.0F), viewport::ScalingPolicy::Fit);
    EXPECT_EQ(viewport.getPixelRect(), (math::Rect2D{0.0F, 60.0F, 1920.0F, 1080.0F}));
    EXPECT_EQ(viewport.getVisibleRect(), (math::Rect2D{0.0F, 0.0F, 1920.0F, 1080.0F}));
    EXPECT_EQ(viewport.toDesign(math::Vec2(960.0F, 600.0F)), math::Vec2(960.0F, 540.0F));
    EXPECT_EQ(viewport.toFramebuffer(math::Vec2(0.0F, 0.0F)), math::Vec2(0.0F, 60.0F));
    EXPECT_EQ(viewport.getScaling(), viewport::ScalingPolicy::Fit);
    EXPECT_EQ(viewport.getDesignSize(), math::Vec2(1920.0F, 1080.0F));
    EXPECT_EQ(viewport.getFramebufferSize(), math::Vec2(1920.0F, 1200.0F));
}

TEST(ViewportTest, ExpandFillsTheScreenAroundTheDesignArea) {
    graphics::Viewport viewport;
    viewport.update(math::Vec2(2340.0F, 1080.0F), math::Vec2(1920.0F, 1080.0F), viewport::ScalingPolicy::Expand, math::Insets{90.0F, 0.0F, 90.0F, 40.0F});
    EXPECT_EQ(viewport.getPixelRect(), (math::Rect2D{0.0F, 0.0F, 2340.0F, 1080.0F}));
    EXPECT_EQ(viewport.getVisibleRect(), (math::Rect2D{-210.0F, 0.0F, 2340.0F, 1080.0F}));
    EXPECT_EQ(viewport.getSafeRect(), (math::Rect2D{-120.0F, 0.0F, 2160.0F, 1040.0F}));
    EXPECT_EQ(viewport.getPixelsPerUnit(), math::Vec2(1.0F, 1.0F));
}

// A screen of the shape of the design area shows exactly the design area, whatever rounding a scale such as 25 over 24 brings, so the visible and safe areas start at 0 and never at a tiny negative number that prints as -0.
TEST(ViewportTest, ShowsExactlyTheDesignAreaOnAScreenOfItsShape) {
    graphics::Viewport viewport;
    for (const viewport::ScalingPolicy policy : {viewport::ScalingPolicy::Expand, viewport::ScalingPolicy::Fill, viewport::ScalingPolicy::FitWidth}) {
        viewport.update(math::Vec2(2000.0F, 1125.0F), math::Vec2(1920.0F, 1080.0F), policy);
        EXPECT_EQ(viewport.getVisibleRect(), (math::Rect2D{0.0F, 0.0F, 1920.0F, 1080.0F})) << core::EnumNames<viewport::ScalingPolicy>::name(policy);
        EXPECT_FALSE(std::signbit(viewport.getVisibleRect().x)) << core::EnumNames<viewport::ScalingPolicy>::name(policy);
        EXPECT_FALSE(std::signbit(viewport.getSafeRect().x)) << core::EnumNames<viewport::ScalingPolicy>::name(policy);
    }
}

TEST(ViewportTest, FillStretchAndPixelPerfect) {
    graphics::Viewport viewport;
    viewport.update(math::Vec2(1000.0F, 1000.0F), math::Vec2(2000.0F, 1000.0F), viewport::ScalingPolicy::Fill);
    EXPECT_EQ(viewport.getVisibleRect(), (math::Rect2D{500.0F, 0.0F, 1000.0F, 1000.0F}));

    viewport.update(math::Vec2(1000.0F, 1000.0F), math::Vec2(2000.0F, 1000.0F), viewport::ScalingPolicy::Stretch);
    EXPECT_EQ(viewport.getPixelsPerUnit(), math::Vec2(0.5F, 1.0F));

    viewport.update(math::Vec2(1000.0F, 700.0F), math::Vec2(320.0F, 180.0F), viewport::ScalingPolicy::PixelPerfect);
    EXPECT_EQ(viewport.getPixelRect(), (math::Rect2D{20.0F, 80.0F, 960.0F, 540.0F}));

    viewport.update(math::Vec2(0.0F, 0.0F), math::Vec2(0.0F, 0.0F), viewport::ScalingPolicy::Fit);
    EXPECT_EQ(viewport.getFramebufferSize(), math::Vec2(1.0F, 1.0F));
}

TEST(ViewportTest, FitsTheWidthOrScalesNothing) {
    // A tall screen shows the whole design width and more height above and below the design area.
    graphics::Viewport viewport;
    viewport.update(math::Vec2(1080.0F, 2400.0F), math::Vec2(1920.0F, 1080.0F), viewport::ScalingPolicy::FitWidth);
    EXPECT_EQ(viewport.getPixelRect(), (math::Rect2D{0.0F, 0.0F, 1080.0F, 2400.0F}));
    const math::Rect2D visible = viewport.getVisibleRect();
    EXPECT_EQ(visible.x, 0.0F);
    EXPECT_EQ(visible.width, 1920.0F);
    EXPECT_NEAR(visible.height, 4266.67F, 0.01F);
    EXPECT_NEAR(visible.getCenter().y, 540.0F, 0.01F);

    // Without scaling a design unit is a point, so the visible area follows the window from the top left.
    viewport.update(math::Vec2(2560.0F, 1600.0F), math::Vec2(1920.0F, 1080.0F), viewport::ScalingPolicy::None, {}, 2.0F);
    EXPECT_EQ(viewport.getVisibleRect(), (math::Rect2D{0.0F, 0.0F, 1280.0F, 800.0F}));
    EXPECT_EQ(viewport.getPixelsPerUnit(), math::Vec2(2.0F, 2.0F));
}

TEST(ViewportTest, PixelPerfectShrinksByWholeDivisorsOnSmallFramebuffers) {
    graphics::Viewport viewport;
    viewport.update(math::Vec2(800.0F, 600.0F), math::Vec2(1920.0F, 1080.0F), viewport::ScalingPolicy::PixelPerfect);
    EXPECT_EQ(viewport.getPixelRect(), (math::Rect2D{80.0F, 120.0F, 640.0F, 360.0F}));
    EXPECT_EQ(viewport.getVisibleRect(), (math::Rect2D{0.0F, 0.0F, 1920.0F, 1080.0F}));
    EXPECT_EQ(viewport.getPixelsPerUnit(), math::Vec2(1.0F / 3.0F, 1.0F / 3.0F));

    viewport.update(math::Vec2(960.0F, 540.0F), math::Vec2(1920.0F, 1080.0F), viewport::ScalingPolicy::PixelPerfect);
    EXPECT_EQ(viewport.getPixelRect(), (math::Rect2D{0.0F, 0.0F, 960.0F, 540.0F}));
}

// A centered viewport lands on whole pixels, where the GPU places it, so pixel art never starts half a pixel in and input maps to the pixels the screen shows.
TEST(ViewportTest, LandsOnWholePixels) {
    graphics::Viewport viewport;
    viewport.update(math::Vec2(1001.0F, 601.0F), math::Vec2(500.0F, 300.0F), viewport::ScalingPolicy::PixelPerfect);
    EXPECT_EQ(viewport.getPixelRect(), (math::Rect2D{1.0F, 1.0F, 1000.0F, 600.0F}));
    EXPECT_EQ(viewport.getPixelsPerUnit(), math::Vec2(2.0F, 2.0F));
    EXPECT_EQ(viewport.toFramebuffer(math::Vec2(10.0F, 20.0F)), math::Vec2(21.0F, 41.0F));

    viewport.update(math::Vec2(1366.0F, 769.0F), math::Vec2(1920.0F, 1080.0F), viewport::ScalingPolicy::Fit);
    const math::Rect2D fitted = viewport.getPixelRect();

    for (const float edge : {fitted.x, fitted.y, fitted.getRight(), fitted.getBottom()}) {
        EXPECT_EQ(edge, std::round(edge));
    }

    EXPECT_EQ(viewport.toDesign(fitted.getMin()), math::Vec2(0.0F, 0.0F));

    // A design that fits into less than a pixel still takes one, so every conversion stays finite.
    viewport.update(math::Vec2(1.0F, 2.0F), math::Vec2(1920.0F, 1080.0F), viewport::ScalingPolicy::Fit);
    EXPECT_EQ(viewport.getPixelRect(), (math::Rect2D{0.0F, 1.0F, 1.0F, 1.0F}));
    EXPECT_TRUE(std::isfinite(viewport.toDesign(math::Vec2(1.0F, 1.0F)).y));
    EXPECT_TRUE(std::isfinite(viewport.getSafeRect().height));
}

} // namespace haylen::graphics
