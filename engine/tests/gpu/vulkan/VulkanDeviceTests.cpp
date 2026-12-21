#include <gtest/gtest.h>

#include <array>
#include <chrono>
#include <cstdint>
#include <memory>
#include <optional>
#include <span>
#include <stdexcept>
#include <string>
#include <vector>

#include "gpu/support/GpuFixture.hpp"
#include "gpu/support/LoggedErrors.hpp"
#include "gpu/support/OffscreenSurface.hpp"
#include "gpu/support/ReadableSurface.hpp"
#include "gpu/support/SecondSurface.hpp"
#include "gpu/vulkan/Device.hpp"
#include "gpu/vulkan/Swapchain.hpp"
#include "haylen/math/Color.hpp"
#include "support/ContractRule.hpp"

namespace haylen::gpu::vulkan {

// The Vulkan device with dynamic rendering turned off, so the render passes and framebuffers that GPUs without dynamic rendering take run on every machine with Vulkan, under its validation.
class VulkanDeviceTest : public ::testing::Test {
  protected:
    static constexpr int kSize = 16;
    static constexpr std::chrono::seconds kReadTimeout{10};

    void SetUp() override {
        errors = std::make_unique<test::LoggedErrors>();

        try {
            device = std::make_unique<Device>(std::nullopt, Device::Settings{.validation = true, .dynamicRendering = false});
        } catch (const std::runtime_error& error) {
            GTEST_SKIP() << "The Vulkan device cannot start on this machine: " << error.what();
        }
    }

    void TearDown() override {
        device.reset();

        if (!IsSkipped()) {
            errors->reportAsFailures();
        }
    }

    [[nodiscard]] std::vector<std::uint8_t> read(gpu::Device::Image image) {
        const std::unique_ptr<gpu::Device::Readback> copy = device->readImage(image, kSize, kSize, gpu::Device::ReadbackLayout::Rgba8);
        const auto deadline = std::chrono::steady_clock::now() + kReadTimeout;
        while (std::chrono::steady_clock::now() < deadline) {
            if (std::optional<std::vector<std::uint8_t>> pixels = copy->poll()) {
                return *pixels;
            }

            device->commit();
        }

        throw std::runtime_error("The copy of the render target did not finish.");
    }

    // The device reports the loss of its GPU, as it does once the driver answers that the GPU was lost.
    static void lose(Device& target) {
        target.markLost(VK_ERROR_DEVICE_LOST);
    }

    void clear(gpu::Device::Image image, math::Color color, gpu::Device::Image resolve = {}) {
        const gpu::Device::ColorAttachment attachment{.image = image, .store = resolve.isValid() ? gpu::Device::Store::Discard : gpu::Device::Store::Store, .clear = color, .resolve = resolve};
        device->beginPass({.colors = std::span(&attachment, 1), .label = "haylen-test-clear"});
        device->endPass();
    }

    std::unique_ptr<test::LoggedErrors> errors;
    std::unique_ptr<Device> device;
};

TEST_F(VulkanDeviceTest, ResolvesAndKeepsAttachmentsThroughRenderPasses) {
    ASSERT_FALSE(device->isRenderingDynamically());
    const gpu::Device::Image multisampled = device->makeImage({.width = kSize, .height = kSize, .sampleCount = 4, .kind = gpu::Device::ImageKind::RenderTarget, .label = "haylen-test-multisampled"});
    const gpu::Device::Image target = device->makeImage({.width = kSize, .height = kSize, .kind = gpu::Device::ImageKind::RenderTarget, .label = "haylen-test-target"});

    clear(multisampled, math::Color{0.0F, 1.0F, 0.0F, 1.0F}, target);
    const gpu::Device::ColorAttachment kept{.image = target, .load = gpu::Device::Load::Keep};
    device->beginPass({.colors = std::span(&kept, 1)});
    device->endPass();
    device->commit();

    const std::vector<std::uint8_t> pixels = read(target);
    ASSERT_EQ(pixels.size(), static_cast<std::size_t>(kSize * kSize * 4));
    EXPECT_EQ((std::array<std::uint8_t, 4>{pixels[0], pixels[1], pixels[2], pixels[3]}), (std::array<std::uint8_t, 4>{0, 255, 0, 255}));
    device->destroy(multisampled);
    device->destroy(target);
}

// A pass that resolves its depth makes a render pass of the second version with the resolve of the depth, under validation, and the next pass keeps the depth it resolved.
TEST_F(VulkanDeviceTest, ResolvesDepthThroughRenderPasses) {
    if (!device->getCapabilities().hasDepthResolve(gpu::Device::DepthResolve::SampleZero)) {
        GTEST_SKIP() << "The Vulkan driver of this machine resolves no depth, which needs Vulkan 1.2 or \"VK_KHR_depth_stencil_resolve\".";
    }

    const gpu::Device::PixelFormat format = gpu::Device::PixelFormat::Depth32Float;
    const gpu::Device::Image colorSamples = device->makeImage({.width = kSize, .height = kSize, .sampleCount = 4, .kind = gpu::Device::ImageKind::RenderTarget, .transient = true, .label = "haylen-test-color-samples"});
    const gpu::Device::Image depthSamples = device->makeImage({.width = kSize, .height = kSize, .sampleCount = 4, .format = format, .kind = gpu::Device::ImageKind::DepthStencil, .label = "haylen-test-depth-samples"});
    const gpu::Device::Image target = device->makeImage({.width = kSize, .height = kSize, .kind = gpu::Device::ImageKind::RenderTarget, .label = "haylen-test-target"});
    const gpu::Device::Image depth = device->makeImage({.width = kSize, .height = kSize, .format = format, .kind = gpu::Device::ImageKind::DepthStencil, .label = "haylen-test-resolved-depth"});

    const gpu::Device::ColorAttachment resolved{.image = colorSamples, .store = gpu::Device::Store::Discard, .clear = math::Color{0.0F, 0.0F, 1.0F, 1.0F}, .resolve = target};
    device->beginPass({.colors = std::span(&resolved, 1), .depthStencil = gpu::Device::DepthStencilAttachment{.image = depthSamples, .clearDepth = 0.25F, .resolve = depth}, .label = "haylen-test-depth-resolve"});
    device->endPass();
    const gpu::Device::ColorAttachment kept{.image = target, .load = gpu::Device::Load::Keep};
    device->beginPass({.colors = std::span(&kept, 1), .depthStencil = gpu::Device::DepthStencilAttachment{.image = depth, .depthLoad = gpu::Device::Load::Keep, .depthStore = gpu::Device::Store::Store}, .label = "haylen-test-kept-depth"});
    device->endPass();
    device->commit();

    const std::vector<std::uint8_t> pixels = read(target);
    ASSERT_EQ(pixels.size(), static_cast<std::size_t>(kSize * kSize * 4));
    EXPECT_EQ((std::array<std::uint8_t, 4>{pixels[0], pixels[1], pixels[2], pixels[3]}), (std::array<std::uint8_t, 4>{0, 0, 255, 255}));
    for (const gpu::Device::Image image : {colorSamples, depthSamples, target, depth}) {
        device->destroy(image);
    }
}

// The framebuffers of destroyed render targets go with them, while the frames in flight may still draw with them.
TEST_F(VulkanDeviceTest, ReleasesTheFramebuffersOfDestroyedImages) {
    std::vector<gpu::Device::Pool> before;
    device->readPools(before);

    for (int frame = 0; frame < 32; ++frame) {
        const gpu::Device::Image target = device->makeImage({.width = kSize, .height = kSize, .kind = gpu::Device::ImageKind::RenderTarget});
        clear(target, math::Color{1.0F, 0.0F, 0.0F, 1.0F});
        device->commit();
        device->destroy(target);
    }

    device->commit();

    std::vector<gpu::Device::Pool> after;
    device->readPools(after);
    ASSERT_EQ(after.size(), before.size());

    for (std::size_t index = 0; index < after.size(); ++index) {
        EXPECT_EQ(after[index].used, before[index].used) << after[index].name;
    }
}

// A frame that the loss of the GPU abandons lets go of the images it took from the swapchains, so the window and the surfaces beyond it go without waiting for a present that never comes.
TEST_F(VulkanDeviceTest, LetsGoOfTheSurfacesOfAFrameThatALossAbandoned) {
    test::OffscreenSurface offscreen(gpu::Device::Api::Vulkan);
    std::unique_ptr<test::SecondSurface> window;
    std::unique_ptr<test::SecondSurface> output;
    try {
        window = std::make_unique<test::SecondSurface>(*device, offscreen, kSize * 4, kSize * 3);
        output = std::make_unique<test::SecondSurface>(*device, offscreen, kSize * 2, kSize);
    } catch (const std::runtime_error& error) {
        GTEST_SKIP() << error.what();
    }

    auto windowed = std::make_unique<Device>(window->getSurface(), Device::Settings{.validation = true});
    const int number = windowed->addSurface(output->getSurface());
    try {
        for (const int surface : {0, number}) {
            windowed->beginPass({.load = gpu::Device::Load::Clear, .label = "haylen-test-lost-frame", .surface = surface});
            windowed->endPass();
        }
    } catch (const std::runtime_error& error) {
        // Windows makes no swapchain for a process without a desktop, such as one that a service or a remote shell starts.
        if (std::string(error.what()).find("no desktop") == std::string::npos) {
            throw;
        }

        GTEST_SKIP() << error.what();
    }

    lose(*windowed);
    windowed->commit();
    EXPECT_TRUE(windowed->isLost());
    EXPECT_TRUE(errors->take("The Vulkan device stopped working"));

    EXPECT_NO_THROW(windowed->removeSurface(number));
    EXPECT_NO_THROW(windowed->detachSurface());
    windowed.reset();
}

// Vulkan would make such an image against its rules, which only validation reports.
TEST_F(VulkanDeviceTest, RefusesImagesBeyondTheLimitsOfTheirFormat) {
    EXPECT_EQ(test::ContractRule::of([&] { (void)device->makeImage({.width = kSize, .height = kSize, .mipLevels = 6, .kind = gpu::Device::ImageKind::RenderTarget, .label = "haylen-test-levels"}); }), gpu::ContractError::Rule::Image);
    EXPECT_EQ(test::ContractRule::of([&] { (void)device->makeImage({.width = kSize, .height = kSize, .layers = 2, .kind = gpu::Device::ImageKind::RenderTarget, .label = "haylen-test-flat-layers"}); }), gpu::ContractError::Rule::Image);
    EXPECT_EQ(test::ContractRule::of([&] { (void)device->makeImage({.type = gpu::Device::TextureType::Array, .width = kSize, .height = kSize, .layers = 1 << 24, .label = "haylen-test-layers"}); }), gpu::ContractError::Rule::Image);
}

// An app without a window shows itself only on the surfaces of plugins, such as the image reader of a car display on Android, which may offer only a format that the window would not take, so the first surface sets the format that the swapchains draw with.
TEST_F(VulkanDeviceTest, ClearsANativeSurfaceOfAPluginWithoutAWindow) {
    test::OffscreenSurface offscreen(gpu::Device::Api::Vulkan);
    std::unique_ptr<test::ReadableSurface> readable;
    try {
        readable = std::make_unique<test::ReadableSurface>(*device, offscreen, kSize, kSize);
    } catch (const std::runtime_error& error) {
        GTEST_SKIP() << error.what();
    }

    const int number = device->addSurface(readable->getSurface());
    const math::Color green{0.0F, 1.0F, 0.0F, 1.0F};
    device->beginPass({.clear = green, .label = "haylen-test-windowless", .surface = number});
    device->endPass();
    device->commit();

    const auto deadline = std::chrono::steady_clock::now() + kReadTimeout;
    std::optional<math::Color> middle = readable->readMiddle();
    while ((!middle.has_value() || !test::GpuFixture::isNear(*middle, green)) && std::chrono::steady_clock::now() < deadline) {
        middle = readable->readMiddle();
    }

    ASSERT_TRUE(middle.has_value()) << "The surface received no image of the device.";
    EXPECT_TRUE(test::GpuFixture::isNear(*middle, green));
    device->removeSurface(number);
    device->commit();
}

// A swapchain takes the color format that the other swapchains of the device take where its surface offers it, so every surface draws through the same pipelines, and eight bits a channel otherwise. A swapchain of extended range takes half floats in extended sRGB where the surface offers them, and the standard format otherwise.
TEST(VulkanSwapchainTest, TakesTheColorFormatThatTheDeviceDrawsWith) {
    constexpr VkColorSpaceKHR kStandard = VK_COLOR_SPACE_SRGB_NONLINEAR_KHR;
    constexpr VkColorSpaceKHR kExtended = VK_COLOR_SPACE_EXTENDED_SRGB_NONLINEAR_EXT;
    const std::array<VkSurfaceFormatKHR, 2> both{{{VK_FORMAT_B8G8R8A8_UNORM, kStandard}, {VK_FORMAT_R8G8B8A8_UNORM, kStandard}}};
    const std::array<VkSurfaceFormatKHR, 1> rgba{{{VK_FORMAT_R8G8B8A8_UNORM, kStandard}}};
    const std::array<VkSurfaceFormatKHR, 3> bright{{{VK_FORMAT_B8G8R8A8_UNORM, kStandard}, {VK_FORMAT_R16G16B16A16_SFLOAT, kStandard}, {VK_FORMAT_R16G16B16A16_SFLOAT, kExtended}}};

    EXPECT_EQ(Swapchain::chooseFormat(both, VK_FORMAT_UNDEFINED, kStandard).format, VK_FORMAT_B8G8R8A8_UNORM);
    EXPECT_EQ(Swapchain::chooseFormat(both, VK_FORMAT_R8G8B8A8_UNORM, kStandard).format, VK_FORMAT_R8G8B8A8_UNORM);
    EXPECT_EQ(Swapchain::chooseFormat(rgba, VK_FORMAT_B8G8R8A8_UNORM, kStandard).format, VK_FORMAT_R8G8B8A8_UNORM);

    const VkSurfaceFormatKHR extended = Swapchain::chooseFormat(bright, VK_FORMAT_UNDEFINED, kExtended);
    EXPECT_EQ(extended.format, VK_FORMAT_R16G16B16A16_SFLOAT);
    EXPECT_EQ(extended.colorSpace, kExtended);
    EXPECT_EQ(Swapchain::chooseFormat(both, VK_FORMAT_UNDEFINED, kExtended).colorSpace, kStandard);
    EXPECT_EQ(Swapchain::chooseFormat(bright, VK_FORMAT_UNDEFINED, kStandard).format, VK_FORMAT_B8G8R8A8_UNORM);
}

// FIFO is the one mode that every surface offers, so a surface without the others presents the frames at the pace of the display, which the swapchain reports.
TEST(VulkanSwapchainTest, PresentsWithoutVerticalSyncOnlyWhereTheSurfaceOffersIt) {
    const std::array<VkPresentModeKHR, 3> every{VK_PRESENT_MODE_FIFO_KHR, VK_PRESENT_MODE_IMMEDIATE_KHR, VK_PRESENT_MODE_MAILBOX_KHR};
    const std::array<VkPresentModeKHR, 2> immediate{VK_PRESENT_MODE_FIFO_KHR, VK_PRESENT_MODE_IMMEDIATE_KHR};
    const std::array<VkPresentModeKHR, 1> fifo{VK_PRESENT_MODE_FIFO_KHR};

    EXPECT_EQ(Swapchain::choosePresentMode(every, true), VK_PRESENT_MODE_FIFO_KHR);
    EXPECT_EQ(Swapchain::choosePresentMode(every, false), VK_PRESENT_MODE_MAILBOX_KHR);
    EXPECT_EQ(Swapchain::choosePresentMode(immediate, false), VK_PRESENT_MODE_IMMEDIATE_KHR);
    EXPECT_EQ(Swapchain::choosePresentMode(fifo, false), VK_PRESENT_MODE_FIFO_KHR);
}

} // namespace haylen::gpu::vulkan
