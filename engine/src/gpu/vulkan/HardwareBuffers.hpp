#pragma once

#include <optional>
#include <span>

#include <volk.h>

namespace haylen::gpu::vulkan {

class Context;

// The buffers of the platform that the compositor of the window shows, into which the device draws the frames that present with the transactions of the window, such as the `AHardwareBuffer` of Android. A platform without such buffers has no extensions for them, so the device draws every frame into the swapchain.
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

    // Destroys the image and lets go of its buffer, which the compositor keeps while it still shows it.
    static void destroy(const Context& context, const Image& image) noexcept;

    // Closes the file descriptor of a fence that the compositor handed over.
    static void closeFence(int fence) noexcept;
};

} // namespace haylen::gpu::vulkan
