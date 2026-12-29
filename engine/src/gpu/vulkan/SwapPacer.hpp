#pragma once

#include <memory>

#include <volk.h>

#include "haylen/gpu/Surface.hpp"

namespace haylen::gpu::vulkan {

class Context;

// Presents the frames of a swapchain at the pace of the display, where the platform has a library that does. It lasts as long as its swapchain, and goes before it once the GPU finished every frame.
class SwapPacer {
  public:
    // The pacer of the swapchain, or null where the platform paces no frames or the library does not run on the device.
    [[nodiscard]] static std::unique_ptr<SwapPacer> start(const Context& context, const Surface::Pacing& pacing, VkSwapchainKHR swapchain);

    SwapPacer() = default;
    SwapPacer(const SwapPacer&) = delete;
    SwapPacer& operator=(const SwapPacer&) = delete;
    virtual ~SwapPacer() = default;

    // Presents the frame as `vkQueuePresentKHR` does, after it waited for the refresh that the frame aims at.
    [[nodiscard]] virtual VkResult present(const VkPresentInfoKHR& info) = 0;
};

} // namespace haylen::gpu::vulkan
