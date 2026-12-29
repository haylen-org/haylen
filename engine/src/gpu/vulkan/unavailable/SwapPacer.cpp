#include "gpu/vulkan/SwapPacer.hpp"

namespace haylen::gpu::vulkan {

std::unique_ptr<SwapPacer> SwapPacer::start(const Context&, const Surface::Pacing&, VkSwapchainKHR) {
    return nullptr;
}

} // namespace haylen::gpu::vulkan
