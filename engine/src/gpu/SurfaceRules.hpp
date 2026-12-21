#pragma once

#include "haylen/gpu/ContractError.hpp"
#include "haylen/gpu/Device.hpp"
#include "haylen/gpu/Surface.hpp"

namespace haylen::gpu {

// The surfaces that a device draws into: the window, which the platform attaches and detaches, and the surfaces that `addSurface` makes and `removeSurface` ends, which every device checks the same way.
class SurfaceRules final {
  public:
    SurfaceRules() = delete;

    // Throws `ContractError` of the rule `Surface` for a number that names no surface of the device, whose surface the caller found as null, and returns the surface.
    template <typename Found> [[nodiscard]] static Found& require(Found* surface) {
        if (surface == nullptr) {
            throw ContractError(ContractError::Rule::Surface);
        }

        return *surface;
    }

    // Throws `ContractError` of the rule `Surface` for a surface that a frame drew into and has not presented yet, which the platform never takes away before the frame ends.
    static void requireNotDrawn(bool drawn);

    // Throws `ContractError` of the rule `Context` for a surface of OpenGL that comes with another context than the one the device made its objects in.
    static void requireContext(bool sameContext);

    // Throws `ContractError` of the rule `Surface` for a window that the platform attaches while one is attached, or detaches while none is.
    static void requireAttached(bool attached, bool expected);

    // Throws `ContractError` of the rule `Surface` for a drawable without area or larger than its window, since a window shows its drawable at the size of the drawable or larger.
    static void checkSize(const Surface::Size& size);

    // Throws `ContractError` of the rule `Surface` for a surface whose size `checkSize` refuses or whose samples the color and the depth and stencil of the swapchain do not take.
    static void checkSurface(const Device::Capabilities& capabilities, const Surface& surface);

    // Throws `ContractError` of the rule `Surface` for a pacing below zero frames per second.
    static void checkPacing(int framesPerSecond);
};

} // namespace haylen::gpu
