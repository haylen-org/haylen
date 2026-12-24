#include "gpu/support/ImageOwner.hpp"

#include <format>
#include <stdexcept>

#include "haylen/core/EnumNames.hpp"
#include "haylen/gpu/Devices.hpp"

#if defined(HAYLEN_GPU_VULKAN)
#include "gpu/support/vulkan/VulkanImageOwner.hpp"
#endif
#if defined(HAYLEN_GPU_METAL)
#include "gpu/support/metal/MetalImageOwner.hpp"
#endif
#if defined(HAYLEN_GPU_OPENGL) || defined(HAYLEN_GPU_OPENGLES) || defined(HAYLEN_GPU_WEBGL2)
#include "gpu/support/opengl/OpenGlImageOwner.hpp"
#endif
#if defined(HAYLEN_GPU_DIRECT3D11)
#include "gpu/support/d3d11/Direct3D11ImageOwner.hpp"
#endif
#if defined(HAYLEN_GPU_DIRECT3D12)
#include "gpu/support/d3d12/Direct3D12ImageOwner.hpp"
#endif
#if defined(HAYLEN_GPU_WEBGPU)
#include "gpu/support/webgpu/WebGpuImageOwner.hpp"
#endif

namespace haylen::test {

std::unique_ptr<ImageOwner> ImageOwner::make(const gpu::Device& device, OffscreenSurface& surface, const Layout& value) {
    const gpu::Api api = device.getApi();
#if defined(HAYLEN_GPU_VULKAN)
    if (api == gpu::Api::Vulkan) {
        return std::make_unique<VulkanImageOwner>(device.getNativeHandles(), value);
    }
#endif
#if defined(HAYLEN_GPU_METAL)
    if (api == gpu::Api::Metal) {
        return std::make_unique<MetalImageOwner>(device.getNativeHandles(), value);
    }
#endif
    if (gpu::Devices::usesGlContext(api)) {
        std::unique_ptr<ImageOwner> owner = makeOpenGl(surface, api, value);
        if (owner != nullptr) {
            return owner;
        }
    }
#if defined(HAYLEN_GPU_DIRECT3D11)
    if (api == gpu::Api::Direct3D11) {
        return std::make_unique<Direct3D11ImageOwner>(device.getNativeHandles(), value);
    }
#endif
#if defined(HAYLEN_GPU_DIRECT3D12)
    if (api == gpu::Api::Direct3D12) {
        return std::make_unique<Direct3D12ImageOwner>(device.getNativeHandles(), value);
    }
#endif
#if defined(HAYLEN_GPU_WEBGPU)
    if (api == gpu::Api::WebGpu) {
        return std::make_unique<WebGpuImageOwner>(device.getNativeHandles(), value);
    }
#endif
    throw std::runtime_error(std::format("The GPU tests make no image of their own for the device of \"{}\".", core::EnumNames<gpu::Api>::name(api)));
}

gpu::Device::ExternalImage ImageOwner::describe() const {
    const gpu::Device::PixelFormat format = layout.depth ? gpu::Device::PixelFormat::Depth32Float : gpu::Device::PixelFormat::Rgba8;
    const gpu::Device::ExternalImage::Kind kind = layout.cube ? gpu::Device::ExternalImage::Kind::Cube : gpu::Device::ExternalImage::Kind::Texture;
    return {.kind = kind, .handle = getHandle(), .width = layout.width, .height = layout.height, .layers = layout.layers, .format = format, .label = "haylen-test-owned"};
}

#if defined(HAYLEN_GPU_OPENGL) || defined(HAYLEN_GPU_OPENGLES) || defined(HAYLEN_GPU_WEBGL2)
std::unique_ptr<ImageOwner> ImageOwner::makeOpenGl(OffscreenSurface& surface, gpu::Api api, const Layout& value) {
    if (!surface.getSurface().has_value() || surface.getSurface()->gl == nullptr) {
        return nullptr;
    }

    return std::make_unique<OpenGlImageOwner>(*surface.getSurface()->gl, api, value);
}
#else
std::unique_ptr<ImageOwner> ImageOwner::makeOpenGl(OffscreenSurface&, gpu::Api, const Layout&) {
    return nullptr;
}
#endif

} // namespace haylen::test
