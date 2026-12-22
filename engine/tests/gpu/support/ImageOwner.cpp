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

std::unique_ptr<ImageOwner> ImageOwner::make(const gpu::Device& device, OffscreenSurface& surface, int width, int height) {
    const gpu::Api api = device.getApi();
#if defined(HAYLEN_GPU_VULKAN)
    if (api == gpu::Api::Vulkan) {
        return std::make_unique<VulkanImageOwner>(device.getNativeHandles(), width, height);
    }
#endif
#if defined(HAYLEN_GPU_METAL)
    if (api == gpu::Api::Metal) {
        return std::make_unique<MetalImageOwner>(device.getNativeHandles(), width, height);
    }
#endif
    if (gpu::Devices::usesGlContext(api)) {
        std::unique_ptr<ImageOwner> owner = makeOpenGl(surface, api, width, height);
        if (owner != nullptr) {
            return owner;
        }
    }
#if defined(HAYLEN_GPU_DIRECT3D11)
    if (api == gpu::Api::Direct3D11) {
        return std::make_unique<Direct3D11ImageOwner>(device.getNativeHandles(), width, height);
    }
#endif
#if defined(HAYLEN_GPU_DIRECT3D12)
    if (api == gpu::Api::Direct3D12) {
        return std::make_unique<Direct3D12ImageOwner>(device.getNativeHandles(), width, height);
    }
#endif
#if defined(HAYLEN_GPU_WEBGPU)
    if (api == gpu::Api::WebGpu) {
        return std::make_unique<WebGpuImageOwner>(device.getNativeHandles(), width, height);
    }
#endif
    throw std::runtime_error(std::format("The GPU tests make no image of their own for the device of \"{}\".", core::EnumNames<gpu::Api>::name(api)));
}

#if defined(HAYLEN_GPU_OPENGL) || defined(HAYLEN_GPU_OPENGLES) || defined(HAYLEN_GPU_WEBGL2)
std::unique_ptr<ImageOwner> ImageOwner::makeOpenGl(OffscreenSurface& surface, gpu::Api api, int width, int height) {
    if (!surface.getSurface().has_value() || surface.getSurface()->gl == nullptr) {
        return nullptr;
    }

    return std::make_unique<OpenGlImageOwner>(*surface.getSurface()->gl, api, width, height);
}
#else
std::unique_ptr<ImageOwner> ImageOwner::makeOpenGl(OffscreenSurface&, gpu::Api, int, int) {
    return nullptr;
}
#endif

} // namespace haylen::test
