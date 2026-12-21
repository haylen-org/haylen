#include "gpu/SurfaceRules.hpp"

#include "gpu/ImageRules.hpp"

namespace haylen::gpu {

void SurfaceRules::requireNotDrawn(bool drawn) {
    if (drawn) {
        throw ContractError(ContractError::Rule::Surface);
    }
}

void SurfaceRules::requireContext(bool sameContext) {
    if (!sameContext) {
        throw ContractError(ContractError::Rule::Context);
    }
}

void SurfaceRules::requireAttached(bool attached, bool expected) {
    if (attached != expected) {
        throw ContractError(ContractError::Rule::Surface);
    }
}

void SurfaceRules::checkSize(const Surface::Size& size) {
    if (!size.hasArea() || size.windowWidth < size.width || size.windowHeight < size.height) {
        throw ContractError(ContractError::Rule::Surface);
    }
}

// A window draws into a color image of the swapchain and its depth and stencil, which both take its samples.
void SurfaceRules::checkSurface(const Device::Capabilities& capabilities, const Surface& surface) {
    checkSize(surface.size);

    if (!ImageRules::takesSamples(capabilities, Device::PixelFormat::Rgba8, surface.sampleCount) || !ImageRules::takesSamples(capabilities, Device::PixelFormat::Depth24Stencil8, surface.sampleCount)) {
        throw ContractError(ContractError::Rule::Surface);
    }
}

void SurfaceRules::checkPacing(int framesPerSecond) {
    if (framesPerSecond < 0) {
        throw ContractError(ContractError::Rule::Surface);
    }
}

} // namespace haylen::gpu
