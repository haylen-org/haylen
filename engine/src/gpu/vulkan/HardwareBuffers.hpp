#pragma once

#include <cstdint>
#include <optional>
#include <span>

#include <volk.h>

#include "gpu/vulkan/YcbcrConversions.hpp"
#include "haylen/gpu/Device.hpp"

namespace haylen::gpu::vulkan {

class Context;

// The buffers of the platform: the `AHardwareBuffer`s of Android, which the compositor of the window shows, into which the device draws the frames that present with the transactions of the window, and the buffers of the video frames of producers, which programs sample, the `AHardwareBuffer`s of Android, the shared textures of Direct3D 11 on Windows and the DMA-BUFs of Linux. A platform without such buffers has no extensions for them, so the device draws every frame into the swapchain and imports no video frame.
class HardwareBuffers final {
  public:
    // An image of Vulkan in the memory of a buffer of the platform.
    struct Image {
        void* buffer = nullptr;
        VkImage image = VK_NULL_HANDLE;
        VkDeviceMemory memory = VK_NULL_HANDLE;
        VkFormat format = VK_FORMAT_UNDEFINED;
        // The conversion of the colors of a frame of video in planes of YCbCr, which its views and the frame slots that sample it take, or none for a frame of colors.
        YcbcrConversions::Conversion conversion{};
    };

    // A semaphore that one submission waits for, a timeline semaphore with the value it waits for or a binary one.
    struct Fence {
        VkSemaphore semaphore = VK_NULL_HANDLE;
        bool timeline = false;
        std::uint64_t value = 0;
    };

    // How the device takes a video frame from its producer: the queue family that the producer releases it from and the layout it leaves it in.
    struct Acquire {
        std::uint32_t queueFamily = VK_QUEUE_FAMILY_IGNORED;
        VkImageLayout layout = VK_IMAGE_LAYOUT_UNDEFINED;
    };

    // The extensions of the device that draw into such buffers and hand their fences to the compositor, and that import the buffers and the fences of producers, none where the platform has no such buffers.
    [[nodiscard]] static std::span<const char* const> getExtensions() noexcept;

    // Whether the GPU waits for the fences of producers. The fences of Direct3D on Windows are timelines, which it waits for only with the timeline semaphores of Vulkan 1.2 and with a driver that imports such fences.
    [[nodiscard]] static bool importsFences(VkPhysicalDevice gpu, bool timelines) noexcept;

    // The kinds and the formats of the frames of producers that the device imports with the extensions, as the bits of `gpu::Device::Capabilities::frameImports` and `frameFormats`, the formats of video only where the device has the conversions of YCbCr.
    [[nodiscard]] static std::uint8_t getFrameImports() noexcept;
    [[nodiscard]] static std::uint8_t getFrameFormats(bool conversions) noexcept;
    [[nodiscard]] static Acquire getAcquire() noexcept;

    // The GPU of the device as `gpu::NativeHandles::adapter` names it for producers, or 0 where the system names none.
    [[nodiscard]] static std::uint64_t getAdapter(const Context& context);

    // Makes an image that the passes draw into in a buffer of the size and the color format, or nothing for a format that no buffer of the platform holds. Throws `std::runtime_error` when the platform or Vulkan refuses the buffer.
    [[nodiscard]] static std::optional<Image> make(const Context& context, VkExtent2D extent, VkFormat format);

    // Makes an image that programs sample over the buffer of a video frame of a producer outside the device, whose memory Vulkan frees, while the producer keeps its buffer until the release of the frame, so `buffer` names a buffer of Android without owning it. A frame of video takes its conversion of YCbCr from the conversions of the device. Returns nothing for a buffer that does not match the size and the format of the frame, or that Vulkan cannot sample, where the platform has no sentence of its own for it. Throws `std::runtime_error` when the platform or Vulkan refuses the buffer.
    [[nodiscard]] static std::optional<Image> importFrame(const Context& context, const gpu::Device::ExternalFrame& frame, YcbcrConversions& conversions);

    // Makes a semaphore whose payload is a copy of the fence of the frame, which one submission waits for. Throws `std::runtime_error` when Vulkan refuses the fence.
    [[nodiscard]] static Fence importFence(const Context& context, const gpu::Device::ExternalFrame& frame);

    // Destroys the image and lets go of its buffer, which the compositor keeps while it still shows it.
    static void destroy(const Context& context, const Image& image) noexcept;

    // Closes the file descriptor of a fence that the compositor handed over.
    static void closeFence(int fence) noexcept;
};

} // namespace haylen::gpu::vulkan
