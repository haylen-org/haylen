#include "gpu/vulkan/SwapPacer.hpp"

#include <utility>

#include "gpu/vulkan/Context.hpp"
#include "gpu/vulkan/android/LibraryPacer.hpp"

namespace haylen::gpu::vulkan {

std::unique_ptr<SwapPacer> SwapPacer::start(const Context& context, const Surface::Pacing& pacing, VkSwapchainKHR swapchain) {
    auto pacer = std::make_unique<LibraryPacer>(context, pacing, swapchain);
    return pacer->isRunning() ? std::move(pacer) : nullptr;
}

} // namespace haylen::gpu::vulkan
