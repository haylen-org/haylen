#include "gpu/vulkan/HardwareBuffers.hpp"

namespace haylen::gpu::vulkan {

// The windows of Windows and Linux take every frame through the swapchain, whose compositors take no buffers of the app in a transaction of the window.
std::span<const char* const> HardwareBuffers::getExtensions() noexcept {
    return {};
}

std::optional<HardwareBuffers::Image> HardwareBuffers::make(const Context&, VkExtent2D, VkFormat) {
    return std::nullopt;
}

std::optional<HardwareBuffers::Image> HardwareBuffers::importFrame(const Context&, std::uint64_t, VkExtent2D) {
    return std::nullopt;
}

VkSemaphore HardwareBuffers::importFence(const Context&, int) {
    return VK_NULL_HANDLE;
}

void HardwareBuffers::destroy(const Context&, const Image&) noexcept {}

void HardwareBuffers::closeFence(int) noexcept {}

} // namespace haylen::gpu::vulkan
