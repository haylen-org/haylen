#include <gtest/gtest.h>

#include <array>
#include <bit>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <memory>
#include <optional>
#include <span>
#include <stdexcept>
#include <string>
#include <vector>

#include "core/EmbeddedFiles.hpp"
#include "gpu/support/GpuFixture.hpp"
#include "gpu/support/LoggedErrors.hpp"
#include "gpu/support/OffscreenSurface.hpp"
#include "gpu/support/ReadableSurface.hpp"
#include "gpu/support/SecondSurface.hpp"
#include "gpu/vulkan/Context.hpp"
#include "gpu/vulkan/Device.hpp"
#include "gpu/vulkan/Swapchain.hpp"
#include "graphics/DeviceObjects.hpp"
#include "graphics/ResourceGraveyard.hpp"
#include "graphics/ShaderResource.hpp"
#include "haylen/core/EnumNames.hpp"
#include "haylen/core/JobSystem.hpp"
#include "haylen/core/SerialQueue.hpp"
#include "haylen/gpu/DeviceRequest.hpp"
#include "haylen/gpu/NativeHandles.hpp"
#include "haylen/gpu/Surface.hpp"
#include "haylen/gpu/SurfaceKind.hpp"
#include "haylen/graphics/Shader.hpp"
#include "haylen/math/Color.hpp"
#include "support/ContractRule.hpp"

namespace haylen::gpu::vulkan {

// The blocks of a phone stay small beside its memory, and those of a graphics card take the size that keeps their count low.
TEST(VulkanContextTest, SizesItsMemoryBlocksByTheMemoryOfTheDevice) {
    constexpr VkDeviceSize kMegabyte = VkDeviceSize{1024} * 1024;
    EXPECT_EQ(Context::getBlockSize(512 * kMegabyte), 16 * kMegabyte);
    EXPECT_EQ(Context::getBlockSize(3676 * kMegabyte), 32 * kMegabyte);
    EXPECT_EQ(Context::getBlockSize(8192 * kMegabyte), 128 * kMegabyte);
    EXPECT_EQ(Context::getBlockSize(24576 * kMegabyte), 256 * kMegabyte);
}

// The Vulkan device with dynamic rendering turned off, so the render passes and framebuffers that GPUs without dynamic rendering take run on every machine with Vulkan, under its validation.
class VulkanDeviceTest : public ::testing::Test {
  protected:
    static constexpr int kSize = 16;
    static constexpr std::chrono::seconds kReadTimeout{10};

    void SetUp() override {
        errors = std::make_unique<test::LoggedErrors>();

        try {
            device = std::make_unique<Device>(std::nullopt, validated(false));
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

    // The settings of a device under validation that records passes through dynamic rendering, where the GPU has it, or through render passes.
    [[nodiscard]] static Device::Settings validated(bool dynamicRendering) {
        return {.validation = true, .adapter = DeviceOptions::Adapter::HighPerformance, .extendedRange = false, .displayP3 = false, .requests = {}, .dynamicRendering = dynamicRendering};
    }

    void clearSurface(int surface) {
        device->beginPass({.clear = math::Color::white(), .label = "haylen-test-window", .surface = surface});
        device->endPass();
        device->commit();
    }

    [[nodiscard]] std::vector<std::uint8_t> read(gpu::Device::Image image) {
        const std::unique_ptr<gpu::Device::Readback> copy = device->readImage(image, kSize, kSize, gpu::Device::PixelLayout::Rgba8);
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

    // The window system takes the surface back, as it does once a present or an acquire answers that the surface was lost.
    static void loseSurface(Device& target, int number) {
        Device::SurfaceChain& chain = target.requireChain(number);
        static_cast<void>(chain.swapchain->watchSurface(VK_ERROR_SURFACE_LOST_KHR));
        chain.dirty = true;
    }

    [[nodiscard]] static bool hasLostSurface(const Device& target, int number) {
        return target.requireChain(number).swapchain->hasLostSurface();
    }

    void clear(gpu::Device::Image image, math::Color color, gpu::Device::Image resolve = {}) {
        const gpu::Device::ColorAttachment attachment{.image = image, .store = resolve.isValid() ? gpu::Device::Store::Discard : gpu::Device::Store::Store, .clear = color, .resolve = resolve};
        device->beginPass({.colors = std::span(&attachment, 1), .label = "haylen-test-clear"});
        device->endPass();
    }

    // Draws the plane in green over red into an image that the test makes as an XR runtime makes the image of an eye, with a map of density of the whole density in the layout of maps, and returns the color of its middle, which the test copies out itself, since the device reads back no image of another owner.
    [[nodiscard]] math::Color drawFoveated(Device& target) {
        const Context& context = *target.context;
        const VolkDeviceTable& vk = context.getFunctions();
        const VkImageCreateInfo colorInfo{.sType = VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO, .pNext = nullptr, .flags = 0, .imageType = VK_IMAGE_TYPE_2D, .format = VK_FORMAT_R8G8B8A8_UNORM, .extent = {kSize, kSize, 1}, .mipLevels = 1, .arrayLayers = 1, .samples = VK_SAMPLE_COUNT_1_BIT, .tiling = VK_IMAGE_TILING_OPTIMAL, .usage = VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | VK_IMAGE_USAGE_TRANSFER_SRC_BIT, .sharingMode = VK_SHARING_MODE_EXCLUSIVE, .queueFamilyIndexCount = 0, .pQueueFamilyIndices = nullptr, .initialLayout = VK_IMAGE_LAYOUT_UNDEFINED};
        VkImageCreateInfo mapInfo = colorInfo;
        mapInfo.format = VK_FORMAT_R8G8_UNORM;
        mapInfo.usage = VK_IMAGE_USAGE_FRAGMENT_DENSITY_MAP_BIT_EXT | VK_IMAGE_USAGE_TRANSFER_DST_BIT;
        const VmaAllocationCreateInfo onGpu{.flags = 0, .usage = VMA_MEMORY_USAGE_AUTO, .requiredFlags = 0, .preferredFlags = 0, .memoryTypeBits = 0, .pool = VK_NULL_HANDLE, .pUserData = nullptr, .priority = 0.0F, .minAlignment = 0};
        OwnedImage color;
        OwnedImage map;
        Context::check(vmaCreateImage(context.getAllocator(), &colorInfo, &onGpu, &color.image, &color.allocation, nullptr), "make the image of an eye");
        Context::check(vmaCreateImage(context.getAllocator(), &mapInfo, &onGpu, &map.image, &map.allocation, nullptr), "make the map of density of an eye");

        // The runtime hands the image in the layout of attachments and the map, every texel at the whole density, in the layout of maps.
        const VkImageSubresourceRange range{.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT, .baseMipLevel = 0, .levelCount = 1, .baseArrayLayer = 0, .layerCount = 1};
        const VkClearColorValue whole{.float32 = {1.0F, 1.0F, 0.0F, 0.0F}};
        // clang-format off
        submit(target, [&](VkCommandBuffer commands) {
            barrier(vk, commands, color.image, VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL, VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT, VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT);
            barrier(vk, commands, map.image, VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, VK_PIPELINE_STAGE_TRANSFER_BIT, VK_ACCESS_TRANSFER_WRITE_BIT);
            vk.vkCmdClearColorImage(commands, map.image, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, &whole, 1, &range);
            barrier(vk, commands, map.image, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, VK_IMAGE_LAYOUT_FRAGMENT_DENSITY_MAP_OPTIMAL_EXT, VK_PIPELINE_STAGE_FRAGMENT_DENSITY_PROCESS_BIT_EXT, VK_ACCESS_FRAGMENT_DENSITY_MAP_READ_BIT_EXT);
        });
        // clang-format on

        const gpu::Device::Image imported = target.importImage({.handle = std::bit_cast<std::uint64_t>(color.image), .width = kSize, .height = kSize, .foveation = std::bit_cast<std::uint64_t>(map.image), .label = "haylen-test-eye"});
        auto graveyard = std::make_shared<graphics::ResourceGraveyard>();
        graphics::Shader shaders = graphics::Shader::parse(core::EmbeddedFiles::getConformanceShader());
        shaders.getResource()->graveyard = graveyard;
        const gpu::Device::Program program = shaders.getResource()->getProgram(target, preparations, "plane").program.get();
        const gpu::Device::ColorTarget colorTarget{.format = gpu::Device::PixelFormat::Rgba8};
        const gpu::Device::Pipeline pipeline = target.makePipeline({.program = program, .colors = std::span(&colorTarget, 1), .label = "haylen-test-foveated-plane"});

        const gpu::Device::ColorAttachment attachment{.image = imported, .clear = math::Color{1.0F, 0.0F, 0.0F, 1.0F}};
        const std::array<float, 8> params{0.0F, 1.0F, 0.0F, 1.0F, 0.0F, 0.0F, 0.0F, 0.0F};
        target.beginPass({.colors = std::span(&attachment, 1), .label = "haylen-test-foveated"});
        target.applyPipeline(pipeline);
        target.applyBindings({});
        target.applyUniforms(0, std::as_bytes(std::span(params)));
        target.draw(0, 3, 1);
        target.endPass();
        target.commit();
        vk.vkQueueWaitIdle(context.getQueue());

        const math::Color middle = readMiddle(target, color.image);
        target.destroy(pipeline);
        target.destroy(imported);
        shaders = {};
        graphics::DeviceObjects objects(jobs);
        graveyard->collect(target, objects);
        target.commit();
        vk.vkDeviceWaitIdle(context.getDevice());
        vmaDestroyImage(context.getAllocator(), color.image, color.allocation);
        vmaDestroyImage(context.getAllocator(), map.image, map.allocation);
        return middle;
    }

    std::unique_ptr<test::LoggedErrors> errors;
    std::unique_ptr<Device> device;

  private:
    struct OwnedImage {
        VkImage image = VK_NULL_HANDLE;
        VmaAllocation allocation = VK_NULL_HANDLE;
    };

    static void barrier(const VolkDeviceTable& vk, VkCommandBuffer commands, VkImage image, VkImageLayout from, VkImageLayout to, VkPipelineStageFlags stage, VkAccessFlags access) {
        const VkImageMemoryBarrier moved{.sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER, .pNext = nullptr, .srcAccessMask = VK_ACCESS_MEMORY_WRITE_BIT, .dstAccessMask = access, .oldLayout = from, .newLayout = to, .srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED, .dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED, .image = image, .subresourceRange = {.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT, .baseMipLevel = 0, .levelCount = 1, .baseArrayLayer = 0, .layerCount = 1}};
        vk.vkCmdPipelineBarrier(commands, VK_PIPELINE_STAGE_ALL_COMMANDS_BIT, stage, 0, 0, nullptr, 0, nullptr, 1, &moved);
    }

    // Records commands of the test into a command buffer of its own, which the queue of the device runs before the call returns.
    template <typename Record> static void submit(Device& target, const Record& record) {
        const Context& context = *target.context;
        const VolkDeviceTable& vk = context.getFunctions();
        const VkCommandPoolCreateInfo poolInfo{.sType = VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO, .pNext = nullptr, .flags = VK_COMMAND_POOL_CREATE_TRANSIENT_BIT, .queueFamilyIndex = context.getQueueFamily()};
        VkCommandPool pool = VK_NULL_HANDLE;
        Context::check(vk.vkCreateCommandPool(context.getDevice(), &poolInfo, nullptr, &pool), "make the command pool of a test");
        const VkCommandBufferAllocateInfo allocateInfo{.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO, .pNext = nullptr, .commandPool = pool, .level = VK_COMMAND_BUFFER_LEVEL_PRIMARY, .commandBufferCount = 1};
        VkCommandBuffer commands = VK_NULL_HANDLE;
        Context::check(vk.vkAllocateCommandBuffers(context.getDevice(), &allocateInfo, &commands), "make the command buffer of a test");
        const VkCommandBufferBeginInfo beginInfo{.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO, .pNext = nullptr, .flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT, .pInheritanceInfo = nullptr};
        vk.vkBeginCommandBuffer(commands, &beginInfo);
        record(commands);
        vk.vkEndCommandBuffer(commands);

        const VkSubmitInfo submitInfo{.sType = VK_STRUCTURE_TYPE_SUBMIT_INFO, .pNext = nullptr, .waitSemaphoreCount = 0, .pWaitSemaphores = nullptr, .pWaitDstStageMask = nullptr, .commandBufferCount = 1, .pCommandBuffers = &commands, .signalSemaphoreCount = 0, .pSignalSemaphores = nullptr};
        Context::check(vk.vkQueueSubmit(context.getQueue(), 1, &submitInfo, VK_NULL_HANDLE), "run the commands of a test");
        vk.vkQueueWaitIdle(context.getQueue());
        vk.vkDestroyCommandPool(context.getDevice(), pool, nullptr);
    }

    // Copies the image, which rests in the layout of attachments, into a buffer that the CPU reads, and back into that layout.
    [[nodiscard]] static math::Color readMiddle(Device& target, VkImage image) {
        const Context& context = *target.context;
        const VolkDeviceTable& vk = context.getFunctions();
        const VkBufferCreateInfo bufferInfo{.sType = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO, .pNext = nullptr, .flags = 0, .size = VkDeviceSize{kSize} * kSize * 4, .usage = VK_BUFFER_USAGE_TRANSFER_DST_BIT, .sharingMode = VK_SHARING_MODE_EXCLUSIVE, .queueFamilyIndexCount = 0, .pQueueFamilyIndices = nullptr};
        const VmaAllocationCreateInfo readable{.flags = VMA_ALLOCATION_CREATE_HOST_ACCESS_RANDOM_BIT | VMA_ALLOCATION_CREATE_MAPPED_BIT, .usage = VMA_MEMORY_USAGE_AUTO, .requiredFlags = 0, .preferredFlags = 0, .memoryTypeBits = 0, .pool = VK_NULL_HANDLE, .pUserData = nullptr, .priority = 0.0F, .minAlignment = 0};
        VkBuffer buffer = VK_NULL_HANDLE;
        VmaAllocation allocation = VK_NULL_HANDLE;
        VmaAllocationInfo mapped{};
        Context::check(vmaCreateBuffer(context.getAllocator(), &bufferInfo, &readable, &buffer, &allocation, &mapped), "make the buffer that a test reads");

        const VkBufferImageCopy region{.bufferOffset = 0, .bufferRowLength = 0, .bufferImageHeight = 0, .imageSubresource = {.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT, .mipLevel = 0, .baseArrayLayer = 0, .layerCount = 1}, .imageOffset = {}, .imageExtent = {kSize, kSize, 1}};
        // clang-format off
        submit(target, [&](VkCommandBuffer commands) {
            barrier(vk, commands, image, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, VK_PIPELINE_STAGE_TRANSFER_BIT, VK_ACCESS_TRANSFER_READ_BIT);
            vk.vkCmdCopyImageToBuffer(commands, image, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, buffer, 1, &region);
            barrier(vk, commands, image, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL, VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT, VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT);
        });
        // clang-format on

        vmaInvalidateAllocation(context.getAllocator(), allocation, 0, VK_WHOLE_SIZE);
        const auto* pixels = static_cast<const std::uint8_t*>(mapped.pMappedData);
        const std::size_t middle = ((kSize / 2) * kSize + kSize / 2) * 4;
        const math::Color color{static_cast<float>(pixels[middle]) / 255.0F, static_cast<float>(pixels[middle + 1]) / 255.0F, static_cast<float>(pixels[middle + 2]) / 255.0F, static_cast<float>(pixels[middle + 3]) / 255.0F};
        vmaDestroyBuffer(context.getAllocator(), buffer, allocation);
        return color;
    }

    core::JobSystem jobs{[](const std::string& error) { ADD_FAILURE() << error; }};
    core::SerialQueue preparations{jobs, core::JobSystem::Pool::Task};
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
    test::OffscreenSurface offscreen(gpu::Api::Vulkan);
    std::unique_ptr<test::SecondSurface> window;
    std::unique_ptr<test::SecondSurface> output;
    try {
        window = std::make_unique<test::SecondSurface>(*device, offscreen, kSize * 4, kSize * 3);
        output = std::make_unique<test::SecondSurface>(*device, offscreen, kSize * 2, kSize);
    } catch (const std::runtime_error& error) {
        GTEST_SKIP() << error.what();
    }

    auto windowed = std::make_unique<Device>(window->getSurface(), validated(true));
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

// A minimized window of Windows leaves its surface without pixels and tells no new size as it comes back, so the device finds the pixels itself, while it shows the frames of its other surfaces.
TEST_F(VulkanDeviceTest, DrawsAgainIntoAWindowThatWasMinimized) {
    test::OffscreenSurface offscreen(gpu::Api::Vulkan);
    std::unique_ptr<test::SecondSurface> window;
    try {
        window = std::make_unique<test::SecondSurface>(*device, offscreen, kSize * 16, kSize * 12);
    } catch (const std::runtime_error& error) {
        GTEST_SKIP() << error.what();
    }

    const int number = device->addSurface(window->getSurface());
    try {
        clearSurface(number);
    } catch (const std::runtime_error& error) {
        // Windows makes no swapchain for a process without a desktop, such as one that a service or a remote shell starts.
        if (std::string(error.what()).find("no desktop") == std::string::npos) {
            throw;
        }

        GTEST_SKIP() << error.what();
    }

    EXPECT_TRUE(device->getPresentMode(number).has_value());
    if (!window->minimize()) {
        device->removeSurface(number);
        GTEST_SKIP() << "A minimized window keeps the pixels of its surface on this platform.";
    }

    for (int frame = 0; frame < 4; ++frame) {
        clearSurface(number);
    }

    EXPECT_FALSE(device->getPresentMode(number).has_value());

    window->restore();
    clearSurface(number);
    EXPECT_TRUE(device->getPresentMode(number).has_value());
    device->removeSurface(number);
    device->commit();
}

// A window outlives a surface that the window system took back, such as with a new driver of the display, so the next frame draws into a new surface of the same window, while the other surfaces show theirs.
TEST_F(VulkanDeviceTest, DrawsAgainIntoAWindowWhoseSurfaceWasLost) {
    test::OffscreenSurface offscreen(gpu::Api::Vulkan);
    std::unique_ptr<test::SecondSurface> window;
    std::unique_ptr<test::SecondSurface> output;
    try {
        window = std::make_unique<test::SecondSurface>(*device, offscreen, kSize * 16, kSize * 12);
        output = std::make_unique<test::SecondSurface>(*device, offscreen, kSize * 16, kSize * 12);
    } catch (const std::runtime_error& error) {
        GTEST_SKIP() << error.what();
    }

    device->attachSurface(window->getSurface());
    const int number = device->addSurface(output->getSurface());
    try {
        clearSurface(0);
    } catch (const std::runtime_error& error) {
        // Windows makes no swapchain for a process without a desktop, such as one that a service or a remote shell starts.
        if (std::string(error.what()).find("no desktop") == std::string::npos) {
            throw;
        }

        GTEST_SKIP() << error.what();
    }

    for (const int surface : {0, number}) {
        clearSurface(0);
        clearSurface(number);
        ASSERT_TRUE(device->getPresentMode(surface).has_value());
        loseSurface(*device, surface);
        ASSERT_TRUE(hasLostSurface(*device, surface));

        clearSurface(0);
        clearSurface(number);
        EXPECT_FALSE(hasLostSurface(*device, surface));
        EXPECT_TRUE(device->getPresentMode(0).has_value());
        EXPECT_TRUE(device->getPresentMode(number).has_value());
    }

    device->removeSurface(number);
    device->detachSurface();
    device->commit();
    EXPECT_FALSE(device->isLost());
}

// Vulkan would make such an image against its rules, which only validation reports.
TEST_F(VulkanDeviceTest, RefusesImagesBeyondTheLimitsOfTheirFormat) {
    EXPECT_EQ(test::ContractRule::of([&] { static_cast<void>(device->makeImage({.width = kSize, .height = kSize, .mipLevels = 6, .kind = gpu::Device::ImageKind::RenderTarget, .label = "haylen-test-levels"})); }), gpu::ContractError::Rule::Image);
    EXPECT_EQ(test::ContractRule::of([&] { static_cast<void>(device->makeImage({.width = kSize, .height = kSize, .layers = 2, .kind = gpu::Device::ImageKind::RenderTarget, .label = "haylen-test-flat-layers"})); }), gpu::ContractError::Rule::Image);
    EXPECT_EQ(test::ContractRule::of([&] { static_cast<void>(device->makeImage({.type = gpu::Device::TextureType::Array, .width = kSize, .height = kSize, .layers = 1 << 24, .label = "haylen-test-layers"})); }), gpu::ContractError::Rule::Image);
}

// An app without a window shows itself only on the surfaces of plugins, such as the image reader of a car display on Android, which may offer only a format that the window would not take, so the first surface sets the format that the swapchains draw with.
TEST_F(VulkanDeviceTest, ClearsANativeSurfaceOfAPluginWithoutAWindow) {
    test::OffscreenSurface offscreen(gpu::Api::Vulkan);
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

// The image of an eye that an XR runtime foveates comes with its map of density, which every pass into the image reads in the layout where its owner keeps it, through render passes and, where the GPU has it, through dynamic rendering, under validation.
TEST_F(VulkanDeviceTest, DrawsIntoAnImageOfAnotherOwnerByTheMapOfItsFoveation) {
    if (!device->getCapabilities().foveatedImages) {
        GTEST_SKIP() << "The GPU of this machine has no maps of the density of fragments with images that are not subsampled, which \"VK_EXT_fragment_density_map\" brings.";
    }

    const math::Color green{0.0F, 1.0F, 0.0F, 1.0F};
    EXPECT_TRUE(test::GpuFixture::isNear(drawFoveated(*device), green));

    Device dynamic(std::nullopt, validated(true));
    if (dynamic.isRenderingDynamically()) {
        EXPECT_TRUE(test::GpuFixture::isNear(drawFoveated(dynamic), green));
    }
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

// A window system that holds images leaves one for each frame in flight only when the swapchain asks for them beside its own, whatever least it names, and no swapchain asks for more than its surface takes.
TEST(VulkanSwapchainTest, TakesAnImageForEachFrameBesideTheOnesThatTheWindowSystemHolds) {
    VkSurfaceCapabilitiesKHR surface{};
    surface.minImageCount = 2;
    EXPECT_EQ(Swapchain::chooseImageCount(surface, 2, false), 3U);
    EXPECT_EQ(Swapchain::chooseImageCount(surface, 2, true), 4U);

    surface.maxImageCount = 3;
    EXPECT_EQ(Swapchain::chooseImageCount(surface, 2, true), 3U);

    surface.minImageCount = 4;
    surface.maxImageCount = 0;
    EXPECT_EQ(Swapchain::chooseImageCount(surface, 2, true), 5U);
}

// The surface of Android still reports the size that the window had before it turned, and takes images of any size, so the images take the size that the platform told. The surfaces of Windows and X11 take images of their own size alone, and that of Wayland leaves the size to the swapchain. A window that told no size yet gets no images until it tells one.
TEST(VulkanSwapchainTest, SizesTheImagesByTheWindowWhereTheSurfaceTakesAnySize) {
    struct Case {
        const char* name;
        VkExtent2D window;
        VkExtent2D current;
        VkExtent2D minimum;
        VkExtent2D maximum;
        int quarterTurns;
        VkExtent2D expected;
    };

    constexpr VkExtent2D kUndefined{0xFFFFFFFFU, 0xFFFFFFFFU};
    constexpr VkExtent2D kWindow{2424, 1080};
    constexpr std::array<Case, 7> kCases{{
        {"the old size of Android", kWindow, {1080, 2424}, {1, 1}, {4096, 4096}, 0, {2424, 1080}},
        {"the old size of a turned Android display", kWindow, {1080, 2424}, {1, 1}, {4096, 4096}, 1, {1080, 2424}},
        {"the size of Android", kWindow, {2424, 1080}, {1, 1}, {4096, 4096}, 3, {1080, 2424}},
        {"a window past the largest image", kWindow, {2424, 1080}, {1, 1}, {2048, 2048}, 0, {2048, 1080}},
        {"a surface of one size", kWindow, {800, 600}, {800, 600}, {800, 600}, 0, {800, 600}},
        {"a surface without a size", kWindow, kUndefined, {1, 1}, {4096, 4096}, 0, {2424, 1080}},
        {"a window that told no size yet", {0, 0}, {1080, 2424}, {1, 1}, {4096, 4096}, 0, {0, 0}},
    }};
    for (const Case& entry : kCases) {
        VkSurfaceCapabilitiesKHR capabilities{};
        capabilities.currentExtent = entry.current;
        capabilities.minImageExtent = entry.minimum;
        capabilities.maxImageExtent = entry.maximum;
        const int width = static_cast<int>(entry.window.width);
        const int height = static_cast<int>(entry.window.height);
        const VkExtent2D found = Swapchain::chooseExtent(capabilities, {.size = {.width = width, .height = height, .windowWidth = width, .windowHeight = height}}, entry.quarterTurns);
        EXPECT_EQ(found.width, entry.expected.width) << entry.name;
        EXPECT_EQ(found.height, entry.expected.height) << entry.name;
    }
}

// A device meets the extensions and the features that the requests of its owners ask for, starts without an optional request that asks for what the GPU lacks and tells its owner why, and does not start with such a required request, so the platform tries the next graphics API.
TEST_F(VulkanDeviceTest, MeetsTheRequestsOfItsOwnersAndRefusesWhatTheGpuLacks) {
    auto* const physicalDevice = reinterpret_cast<VkPhysicalDevice>(device->getNativeHandles().physicalDevice);
    std::uint32_t count = 0;
    vkEnumerateDeviceExtensionProperties(physicalDevice, nullptr, &count, nullptr);
    std::vector<VkExtensionProperties> available(count);
    vkEnumerateDeviceExtensionProperties(physicalDevice, nullptr, &count, available.data());
    ASSERT_FALSE(available.empty());
    device.reset();

    // Every Vulkan device offers robust buffer access.
    VkPhysicalDeviceFeatures2 robust{.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FEATURES_2, .pNext = nullptr, .features = {}};
    robust.features.robustBufferAccess = VK_TRUE;
    std::vector<std::byte> features(sizeof(robust));
    std::memcpy(features.data(), &robust, sizeof(robust));

    std::string declined;
    DeviceRequest offered{.owner = "The test plugin"};
    offered.vulkan = DeviceRequest::Vulkan{.deviceExtensions = {available.front().extensionName}, .features = {features}};
    DeviceRequest wished{.owner = "The wishing plugin", .required = false};
    wished.vulkan = DeviceRequest::Vulkan{.deviceExtensions = {"VK_HAYLEN_impossible"}};
    wished.onDeclined = [&declined](const std::string& reason) { declined = reason; };

    Device::Settings settings = validated(true);
    settings.requests = {std::make_shared<const DeviceRequest>(offered), std::make_shared<const DeviceRequest>(wished)};
    device = std::make_unique<Device>(std::nullopt, settings);
    EXPECT_EQ(declined, "The wishing plugin needs the extension \"VK_HAYLEN_impossible\" of the Vulkan device, which this GPU does not offer.");
    device.reset();

    DeviceRequest needed = wished;
    needed.owner = "The needing plugin";
    needed.required = true;
    settings.requests = {std::make_shared<const DeviceRequest>(needed)};
    try {
        device = std::make_unique<Device>(std::nullopt, settings);
        ADD_FAILURE() << "A device started without the extension that a required request needs.";
    } catch (const std::runtime_error& error) {
        EXPECT_STREQ(error.what(), "The needing plugin needs the extension \"VK_HAYLEN_impossible\" of the Vulkan device, which this GPU does not offer.");
    }
}

// A driver without the extension of a kind of window refuses that window with a sentence, before the device starts and when a device without a window takes one later, so the player goes on with the next graphics API.
TEST_F(VulkanDeviceTest, RefusesAWindowThatTheDriverCannotDrawInto) {
    device.reset();
    Device::Settings settings = validated(true);
    settings.windowExtensions = false;
    const auto offscreen = std::make_unique<Device>(std::nullopt, settings);
    int named = 0;
    for (const SurfaceKind kind : {SurfaceKind::Win32, SurfaceKind::Xlib, SurfaceKind::Wayland, SurfaceKind::Android}) {
        SCOPED_TRACE(core::EnumNames<SurfaceKind>::name(kind));
        const Surface window{.kind = kind, .size = {.width = kSize, .height = kSize, .windowWidth = kSize, .windowHeight = kSize}};
        EXPECT_THROW(offscreen->attachSurface(window), std::runtime_error);
        EXPECT_THROW(static_cast<void>(offscreen->addSurface(window)), std::runtime_error);
        try {
            const Device drawing(window, settings);
            ADD_FAILURE() << "A device started on a window that its driver cannot draw into.";
        } catch (const std::runtime_error& error) {
            const std::string sentence = error.what();
            EXPECT_TRUE(sentence.starts_with("The Vulkan d")) << sentence;
            named += sentence.find("since it lacks the extension \"VK_KHR_") != std::string::npos ? 1 : 0;
        }
    }

    EXPECT_GT(named, 0);
}

} // namespace haylen::gpu::vulkan
