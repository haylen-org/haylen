#pragma once

#include "gpu/vulkan/SwapPacer.hpp"

namespace haylen::gpu::vulkan {

// Paces the frames of a swapchain through the Android Frame Pacing library. Frames that fit the refresh of the display aim at one refresh after another, and slower ones at every second or third one.
class LibraryPacer final : public SwapPacer {
  public:
    LibraryPacer(const Context& owner, const Surface::Pacing& pacing, VkSwapchainKHR target);
    ~LibraryPacer() override;

    // Whether the library runs on the device.
    [[nodiscard]] bool isRunning() const noexcept {
        return running;
    }

    [[nodiscard]] VkResult present(const VkPresentInfoKHR& info) override;

  private:
    // The library asks which extensions the device has once, and uses the times of the display only where the device turned them on.
    void describeDevice() const;

    const Context& context;
    VkSwapchainKHR swapchain;
    bool running = false;
};

} // namespace haylen::gpu::vulkan
