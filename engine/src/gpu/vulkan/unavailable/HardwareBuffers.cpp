#include "gpu/vulkan/HardwareBuffers.hpp"

namespace haylen::gpu::vulkan {

// The windows of Windows and Linux take every frame through the swapchain, whose compositors take no buffers of the app in a transaction of the window.
std::span<const char* const> HardwareBuffers::getExtensions() noexcept {
    return {};
}

std::optional<HardwareBuffers::Image> HardwareBuffers::make(const Context&, VkExtent2D, VkFormat) {
    return std::nullopt;
}

void HardwareBuffers::destroy(const Context&, const Image&) noexcept {}

void HardwareBuffers::closeFence(int) noexcept {}

} // namespace haylen::gpu::vulkan
