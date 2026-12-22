#pragma once

#include <openxr/openxr.h>

#include <span>

#include "gpu/openxr/Binding.hpp"
#include "runtime/openxr/Instance.hpp"

namespace haylen::platform::openxr {

// The fixed foveation of the views through `XR_FB_foveation`, `XR_FB_foveation_configuration` and `XR_FB_swapchain_update_state`, so the GPU shades fewer pixels toward the edges of the views. The runtime foveates the swapchains of OpenGL ES by itself, and hands those of Vulkan with maps of density through `XR_FB_foveation_vulkan`, which the device draws every pass into an eye by, while the swapchains of the other graphics APIs have no foveation.
class Foveation final {
  public:
    // The levels of the runtime, from none to the most that it offers, which the levels of the engine from 0 to 1 take in even steps.
    static constexpr int kLevels = 3;

    // Whether the runtime foveates the swapchains of the graphics API of the binding, for a device that draws with the foveation of the images where the API needs it.
    [[nodiscard]] static bool isOffered(const Instance& instance, const gpu::openxr::Binding& binding, bool foveatedImages) noexcept;

    // Whether the swapchains of the binding come with maps of density, which the device takes as the foveation of their images.
    [[nodiscard]] static bool hasMaps(const gpu::openxr::Binding& binding) noexcept;

    Foveation(const Instance& instance, XrSession owner);

    [[nodiscard]] float getLevel() const noexcept {
        return static_cast<float>(level) / kLevels;
    }

    // Applies the level of the engine to the swapchains of the views, at the step of the runtime nearest to it.
    void apply(float value, std::span<const XrSwapchain> swapchains);

  private:
    XrSession session;
    PFN_xrCreateFoveationProfileFB createProfile = nullptr;
    PFN_xrDestroyFoveationProfileFB destroyProfile = nullptr;
    PFN_xrUpdateSwapchainFB updateSwapchain = nullptr;
    int level = 0;
};

} // namespace haylen::platform::openxr
