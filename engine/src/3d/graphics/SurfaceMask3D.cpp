#include "3d/graphics/SurfaceMask3D.hpp"

#include "haylen/graphics/Device.hpp"
#include "haylen/math/Color.hpp"

namespace haylen::graphics3d {

void SurfaceMask3D::prepare(graphics::Device& device, int viewWidth, int viewHeight, int viewSamples, gpu::Device::PixelFormat depthFormat) {
    if (mask.isValid() && width == viewWidth && height == viewHeight && samples == viewSamples) {
        return;
    }

    gpu::Device& gpu = device.getGpu();
    width = viewWidth;
    height = viewHeight;
    samples = viewSamples;
    constexpr auto kTarget = gpu::Device::ImageKind::RenderTarget;
    mask = device.own(gpu.makeImage({.width = width, .height = height, .format = kFormat, .kind = kTarget, .label = "haylen-mask3d"}));
    depth = device.own(gpu.makeImage({.width = width, .height = height, .sampleCount = samples, .format = depthFormat, .kind = gpu::Device::ImageKind::DepthStencil, .transient = true, .label = "haylen-mask3d-depth"}));
    maskSamples = {};
    if (samples > 1) {
        maskSamples = device.own(gpu.makeImage({.width = width, .height = height, .sampleCount = samples, .format = kFormat, .kind = kTarget, .transient = true, .label = "haylen-mask3d-samples"}));
    }
}

void SurfaceMask3D::release() noexcept {
    mask = {};
    maskSamples = {};
    depth = {};
    width = 0;
    height = 0;
    samples = 0;
}

gpu::Device::ColorAttachment SurfaceMask3D::getColorAttachment() const noexcept {
    if (samples > 1) {
        return {.image = maskSamples.get(), .load = gpu::Device::Load::Clear, .store = gpu::Device::Store::Discard, .clear = math::Color::transparent(), .resolve = mask.get()};
    }

    return {.image = mask.get(), .load = gpu::Device::Load::Clear, .store = gpu::Device::Store::Store, .clear = math::Color::transparent()};
}

gpu::Device::DepthStencilAttachment SurfaceMask3D::getDepthAttachment(float clearDepth) const noexcept {
    return {.image = depth.get(), .depthLoad = gpu::Device::Load::Clear, .depthStore = gpu::Device::Store::Discard, .clearDepth = clearDepth};
}

} // namespace haylen::graphics3d
