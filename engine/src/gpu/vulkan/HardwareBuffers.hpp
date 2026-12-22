#pragma once

#include <cstdint>
#include <optional>
#include <span>

#include <volk.h>

namespace haylen::gpu::vulkan {

class Context;

// The buffers of the platform, such as the `AHardwareBuffer` of Android: those that the compositor of the window shows, into which the device draws the frames that present with the transactions of the window, and those of the video frames of producers, which programs sample. A platform without such buffers has no extensions for them, so the device draws every frame into the swapchain and imports no video frame.
class HardwareBuffers final {
  public:
    // An image of Vulkan in the memory of a buffer of the platform.
    struct Image {
        void* buffer = nullptr;
        VkImage image = VK_NULL_HANDLE;
        VkDeviceMemory memory = VK_NULL_HANDLE;
    };

    // The extensions of the device that draw into such buffers and hand their fences to the compositor, none where the platform has no such buffers.
    [[nodiscard]] static std::span<const char* const> getExtensions() noexcept;

    // Makes an image that the passes draw into in a buffer of the size and the color format, or nothing for a format that no buffer of the platform holds. Throws `std::runtime_error` when the platform or Vulkan refuses the buffer.
    [[nodiscard]] static std::optional<Image> make(const Context& context, VkExtent2D extent, VkFormat format);

    // Makes an image that programs sample over a buffer of the platform that a producer outside the device made, of the size, whose memory holds a reference of the buffer until Vulkan frees it, so `buffer` names it without owning it. Returns nothing for a buffer of another size or of a format of colors that Vulkan does not read as `VK_FORMAT_R8G8B8A8_UNORM`. Throws `std::runtime_error` when Vulkan refuses the buffer.
    [[nodiscard]] static std::optional<Image> importFrame(const Context& context, std::uint64_t handle, VkExtent2D extent);

    // Makes a semaphore whose payload is a copy of the sync file descriptor of a producer, which one submission waits for. Throws `std::runtime_error` when Vulkan refuses the fence.
    [[nodiscard]] static VkSemaphore importFence(const Context& context, int fence);

    // Destroys the image and lets go of its buffer, which the compositor keeps while it still shows it.
    static void destroy(const Context& context, const Image& image) noexcept;

    // Closes the file descriptor of a fence that the compositor handed over.
    static void closeFence(int fence) noexcept;
};

} // namespace haylen::gpu::vulkan
