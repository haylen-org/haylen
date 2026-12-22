#include "gpu/support/NativeCommands.hpp"

#include <format>
#include <stdexcept>

#include "haylen/core/EnumNames.hpp"
#include "haylen/gpu/Devices.hpp"

#if defined(HAYLEN_GPU_VULKAN)
#include "gpu/support/vulkan/VulkanNativeCommands.hpp"
#endif
#if defined(HAYLEN_GPU_METAL)
#include "gpu/support/metal/MetalNativeCommands.hpp"
#endif
#if defined(HAYLEN_GPU_OPENGL) || defined(HAYLEN_GPU_OPENGLES) || defined(HAYLEN_GPU_WEBGL2)
#include "gpu/support/opengl/OpenGlNativeCommands.hpp"
#endif
#if defined(HAYLEN_GPU_DIRECT3D11)
#include "gpu/support/d3d11/Direct3D11NativeCommands.hpp"
#endif
#if defined(HAYLEN_GPU_DIRECT3D12)
#include "gpu/support/d3d12/Direct3D12NativeCommands.hpp"
#endif
#if defined(HAYLEN_GPU_WEBGPU)
#include "gpu/support/webgpu/WebGpuNativeCommands.hpp"
#endif

namespace haylen::test {

std::unique_ptr<NativeCommands> NativeCommands::make(const gpu::Device& device, OffscreenSurface& surface) {
    const gpu::Api api = device.getApi();
#if defined(HAYLEN_GPU_VULKAN)
    if (api == gpu::Api::Vulkan) {
        return std::make_unique<VulkanNativeCommands>(device.getNativeHandles());
    }
#endif
#if defined(HAYLEN_GPU_METAL)
    if (api == gpu::Api::Metal) {
        return std::make_unique<MetalNativeCommands>();
    }
#endif
    if (gpu::Devices::usesGlContext(api)) {
        std::unique_ptr<NativeCommands> commands = makeOpenGl(surface, api);
        if (commands != nullptr) {
            return commands;
        }
    }
#if defined(HAYLEN_GPU_DIRECT3D11)
    if (api == gpu::Api::Direct3D11) {
        return std::make_unique<Direct3D11NativeCommands>(device.getNativeHandles());
    }
#endif
#if defined(HAYLEN_GPU_DIRECT3D12)
    if (api == gpu::Api::Direct3D12) {
        return std::make_unique<Direct3D12NativeCommands>(device.getNativeHandles());
    }
#endif
#if defined(HAYLEN_GPU_WEBGPU)
    if (api == gpu::Api::WebGpu) {
        return std::make_unique<WebGpuNativeCommands>(device.getNativeHandles());
    }
#endif
    throw std::runtime_error(std::format("The GPU tests record no native commands for the device of \"{}\".", core::EnumNames<gpu::Api>::name(api)));
}

#if defined(HAYLEN_GPU_OPENGL) || defined(HAYLEN_GPU_OPENGLES) || defined(HAYLEN_GPU_WEBGL2)
std::unique_ptr<NativeCommands> NativeCommands::makeOpenGl(OffscreenSurface& surface, gpu::Api api) {
    if (!surface.getSurface().has_value() || surface.getSurface()->gl == nullptr) {
        return nullptr;
    }

    return std::make_unique<OpenGlNativeCommands>(*surface.getSurface()->gl, api);
}
#else
std::unique_ptr<NativeCommands> NativeCommands::makeOpenGl(OffscreenSurface&, gpu::Api) {
    return nullptr;
}
#endif

} // namespace haylen::test
