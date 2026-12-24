#include <gtest/gtest.h>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <string_view>
#include <vector>

#include "gpu/NullDevice.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/Lifetime.hpp"
#include "haylen/gpu/DeviceClient.hpp"
#include "haylen/gpu/GraphicsDeviceClient.hpp"
#include "haylen/graphics/Device.hpp"
#include "haylen/graphics/FrameSourceClient.hpp"
#include "haylen/graphics/FrameSourceProvider.hpp"
#include "haylen/graphics/FrameSourcesClient.hpp"
#include "haylen/graphics/Texture.hpp"
#include "haylen/math/Color.hpp"
#include "haylen/math/Rect2D.hpp"
#include "support/EngineFixture.hpp"
#include "support/FrameRenderer.hpp"
#include "support/Owners.hpp"

namespace haylen::graphics {

// Hands plugins the GPU device that draws the app through `haylen.gpu.Device`, which a plugin keeps while another device replaces a lost one.
class CurrentDeviceTest : public ::testing::Test {
  protected:
    static constexpr std::string_view kGroup = "plugin-pass";

    // A renderer of a plugin that clears an image of its own in a pass of the device, and that loses the GPU right before its pass when it is told to.
    class Painter final : public FrameSourceProvider {
      public:
        explicit Painter(test::EngineFixture& value) : fixture(value) {}

        // The handle of an image that the plugin makes.
        [[nodiscard]] HaylenHandle makeImage() const {
            return device.makeImage({.width = 2, .height = 2, .layers = 1, .mipLevels = 1, .sampleCount = 1, .format = gpu::PixelFormat::Rgba8, .kind = gpu::ImageKind::RenderTarget, .label = "plugin"});
        }

        // Opens a pass that clears the image, which the device refuses out of its time.
        void beginClear(HaylenHandle target) const {
            const std::array<HaylenGpuGraphicsDeviceColorAttachment, 1> colors{gpu::GraphicsDeviceClient::ColorAttachment::toC({.image = target})};
            device.beginPass({.colors = colors, .label = "plugin", .views = 1});
        }

        // Clears the image in a pass of its own.
        void clear(HaylenHandle target) const {
            device.pushDebugGroup(kGroup);
            beginClear(target);
            device.endPass();
            device.popDebugGroup();
        }

        void beginFrame(const FrameSourceClient::Frame&) override {}
        void closeEntry() override {}
        void prepare() override {
            if (atPrepare) {
                atPrepare();
            }
        }
        void upload() override {}
        [[nodiscard]] bool readsScreen() noexcept override {
            return false;
        }
        void renderOffscreen(std::uint64_t) override {
            if (atRender) {
                atRender();
            }

            if (loses) {
                loses = false;
                fixture.device().getGpu().lose();
                lost = device.isLost();
                gapImage = makeImage();
                clear(gapImage);
            }

            clear(image);
        }
        void composite(std::uint64_t, const FrameSourceClient::Pass&) override {}
        void endFrame() noexcept override {}
        [[nodiscard]] FrameSourceClient::Stats getStats() noexcept override {
            return {};
        }

        test::EngineFixture& fixture;
        gpu::GraphicsDeviceClient device = fixture.engine().getClient<gpu::DeviceClient>().getGraphicsDevice();
        HaylenHandle image = makeImage();
        HaylenHandle gapImage = 0;
        std::function<void()> atPrepare;
        std::function<void()> atRender;
        bool loses = false;
        bool lost = false;
    };

    [[nodiscard]] static HaylenResult resultOf(const auto& call) {
        try {
            call();
        } catch (const core::ContractError& error) {
            return error.getResult();
        }

        return HAYLEN_RESULT_OK;
    }

    // Writes pixels of one value into a region of an image of `Rgba8`.
    static void fill(const Painter& painter, HaylenHandle image, math::Rect2D region, std::byte value) {
        const auto width = static_cast<std::int32_t>(region.width);
        const auto height = static_cast<std::int32_t>(region.height);
        const std::vector<std::byte> pixels(static_cast<std::size_t>(width) * static_cast<std::size_t>(height) * 4, value);
        const std::array<HaylenGpuGraphicsDeviceImageWrite, 1> writes{gpu::GraphicsDeviceClient::ImageWrite::toC({.image = image, .x = static_cast<std::int32_t>(region.x), .y = static_cast<std::int32_t>(region.y), .width = width, .height = height, .pixels = pixels})};
        painter.device.writeImages(writes);
    }

    // The pixels of an image of `Rgba8` that the last frame wrote, one value for each, and 0 for those that it left.
    [[nodiscard]] std::vector<int> readWritten(HaylenHandle image, int width, int height) const {
        std::vector<int> read(static_cast<std::size_t>(width) * static_cast<std::size_t>(height), 0);
        for (const gpu::NullDevice::WrittenRegion& write : fixture.device().getGpu().getLastWrites()) {
            for (int index = 0; write.image.id == image && index < write.region.width * write.region.height; ++index) {
                const int place = (write.region.y + index / write.region.width) * width + write.region.x + index % write.region.width;
                read[static_cast<std::size_t>(place)] = std::to_integer<int>(write.pixels[static_cast<std::size_t>(index) * 4]);
            }
        }

        return read;
    }

    // Whether the last frame of the GPU ran the pass of the plugin.
    [[nodiscard]] bool drew() const {
        return std::ranges::any_of(fixture.device().getGpu().getLastFrame().passes, [](const gpu::NullDevice::PassRecord& pass) { return pass.groups.find(kGroup) != std::string::npos; });
    }

    mutable test::EngineFixture fixture;
};

// The GPU stops between two calls of the plugin, which go on without a failure. The handles of the lost device, those that the plugin made on it after the loss included, then name nothing, and the plugin draws again through the object it had.
TEST_F(CurrentDeviceTest, DrawsForAPluginThroughTheDeviceThatReplacesALostOne) {
    Painter painter(fixture);
    FrameSourcesClient sources = fixture.engine().getClient<FrameSourcesClient>();
    const HaylenHandle handle = sources.add(painter.getClient(), test::Owners::make(fixture.engine()));
    // clang-format off
    test::FrameRenderer::renderOnce(fixture, [&sources, handle](core::Engine&) { sources.addOffscreenEntry(handle, 1); });
    // clang-format on
    ASSERT_EQ(fixture.engine().getError(), nullptr);
    EXPECT_TRUE(drew());

    const HaylenHandle lostImage = painter.image;
    bool restored = false;
    core::LifetimeSource listener;
    // clang-format off
    fixture.engine().getEvents().on<Device::GraphicsRestored>([&painter, &restored](const Device::GraphicsRestored&, core::EventBus::Event&) {
        painter.image = painter.makeImage();
        restored = true;
    }, {.owner = listener.getLifetime()});
    // clang-format on
    painter.loses = true;
    ASSERT_TRUE(fixture.frameUntil([&restored] { return restored; }));
    EXPECT_TRUE(painter.lost);
    EXPECT_FALSE(painter.device.isLost());
    for (const HaylenHandle gone : {lostImage, painter.gapImage}) {
        EXPECT_NE(gone, painter.image);
        EXPECT_EQ(resultOf([&] { static_cast<void>(painter.device.getNativeImage(gone)); }), HAYLEN_RESULT_STALE);
    }

    fixture.frames(1);
    EXPECT_EQ(fixture.engine().getError(), nullptr);
    EXPECT_TRUE(drew());
    painter.device.destroyImage(painter.image);
    sources.remove(handle);
}

// A frame takes the images it writes in one call before its first pass. The writes of a plugin, from an update and while the frame prepares, join those of a texture that the app changes in the same frame, a later one over an earlier one, and the passes and writes out of their time fail without breaking the frame.
TEST_F(CurrentDeviceTest, WritesTheImagesOfAPluginAlongWithThoseOfTheEngine) {
    Painter painter(fixture);
    const HaylenHandle image = painter.device.makeImage({.width = 4, .height = 3, .layers = 1, .mipLevels = 1, .sampleCount = 1, .format = gpu::PixelFormat::Rgba8, .kind = gpu::ImageKind::Dynamic, .label = "written"});
    FrameSourcesClient sources = fixture.engine().getClient<FrameSourcesClient>();
    const HaylenHandle handle = sources.add(painter.getClient(), test::Owners::make(fixture.engine()));
    const Texture texture = fixture.engine().getGraphics().createDynamicTexture(2, 2, math::Color::white());
    const std::vector<std::uint8_t> changed(16, 0);
    fixture.device().getGpu().setRecordingWrites(true);

    HaylenResult passInUpdate = HAYLEN_RESULT_OK;
    HaylenResult mipmapsInUpdate = HAYLEN_RESULT_OK;
    HaylenResult passInPrepare = HAYLEN_RESULT_OK;
    HaylenResult writeOutside = HAYLEN_RESULT_OK;
    HaylenResult writeInRender = HAYLEN_RESULT_OK;
    // clang-format off
    painter.atPrepare = [&] {
        passInPrepare = resultOf([&] { painter.beginClear(painter.image); });
        fill(painter, image, {1.0F, 1.0F, 2.0F, 1.0F}, std::byte{2});
    };
    painter.atRender = [&] { writeInRender = resultOf([&] { fill(painter, image, {0.0F, 0.0F, 4.0F, 3.0F}, std::byte{3}); }); };
    test::FrameRenderer::renderOnce(fixture, [&](core::Engine&) {
        fixture.engine().getGraphics().updateTexture(texture, changed);
        fill(painter, image, {0.0F, 0.0F, 4.0F, 3.0F}, std::byte{1});
        passInUpdate = resultOf([&] { painter.beginClear(painter.image); });
        mipmapsInUpdate = resultOf([&] { painter.device.generateMipmaps(image); });
        writeOutside = resultOf([&] { fill(painter, image, {3.0F, 0.0F, 2.0F, 1.0F}, std::byte{4}); });
        sources.addOffscreenEntry(handle, 1);
    });
    // clang-format on

    ASSERT_EQ(fixture.engine().getError(), nullptr);
    for (const HaylenResult refused : {passInUpdate, mipmapsInUpdate, passInPrepare, writeOutside, writeInRender}) {
        EXPECT_EQ(refused, HAYLEN_RESULT_INVALID);
    }

    EXPECT_TRUE(drew());
    EXPECT_EQ(readWritten(image, 4, 3), (std::vector<int>{1, 1, 1, 1, 1, 2, 2, 1, 1, 1, 1, 1}));
    EXPECT_TRUE(std::ranges::any_of(fixture.device().getGpu().getLastWrites(), [image](const gpu::NullDevice::WrittenRegion& write) { return write.image.id != image; }));

    fixture.device().getGpu().setRecordingWrites(false);
    painter.device.destroyImage(image);
    painter.device.destroyImage(painter.image);
    sources.remove(handle);
}

} // namespace haylen::graphics
