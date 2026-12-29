#include "gpu/vulkan/HardwareBuffers.hpp"

namespace haylen::gpu::vulkan {

// A system that runs Vulkan over another graphics API takes every frame through the swapchain and has no buffers of producers that Vulkan imports.
std::span<const char* const> HardwareBuffers::getExtensions() noexcept {
    return {};
}

bool HardwareBuffers::importsFences(VkPhysicalDevice, bool) noexcept {
    return true;
}

std::uint8_t HardwareBuffers::getFrameImports() noexcept {
    return 0;
}

std::uint8_t HardwareBuffers::getFrameFormats(bool) noexcept {
    return 0;
}

HardwareBuffers::Acquire HardwareBuffers::getAcquire() noexcept {
    return {};
}

std::uint64_t HardwareBuffers::getAdapter(const Context&) {
    return 0;
}

std::optional<HardwareBuffers::Image> HardwareBuffers::make(const Context&, VkExtent2D, VkFormat) {
    return std::nullopt;
}

std::optional<HardwareBuffers::Image> HardwareBuffers::importFrame(const Context&, const gpu::Device::ExternalFrame&, YcbcrConversions&) {
    return std::nullopt;
}

HardwareBuffers::Fence HardwareBuffers::importFence(const Context&, const gpu::Device::ExternalFrame&) {
    return {};
}

void HardwareBuffers::destroy(const Context&, const Image&) noexcept {}

void HardwareBuffers::closeFence(int) noexcept {}

} // namespace haylen::gpu::vulkan
