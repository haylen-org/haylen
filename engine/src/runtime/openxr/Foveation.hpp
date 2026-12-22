#pragma once

#include <openxr/openxr.h>

#include <span>

#include "haylen/gpu/Api.hpp"
#include "runtime/openxr/Instance.hpp"

namespace haylen::platform::openxr {

// The fixed foveation of the views through `XR_FB_foveation`, `XR_FB_foveation_configuration` and `XR_FB_swapchain_update_state`, which the runtime applies to the swapchains of OpenGL ES by itself, so the GPU shades fewer pixels toward the edges of the views. The swapchains of the other graphics APIs need images that the device draws with a map of their density, which the devices of the engine do not take.
class Foveation final {
  public:
    // The levels of the runtime, from none to the most that it offers, which the levels of the engine from 0 to 1 take in even steps.
    static constexpr int kLevels = 3;

    // Whether the runtime foveates the swapchains of the graphics API.
    [[nodiscard]] static bool isOffered(const Instance& instance, gpu::Api api) noexcept;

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
