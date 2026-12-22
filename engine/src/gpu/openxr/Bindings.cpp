#include "gpu/openxr/Bindings.hpp"

#if defined(HAYLEN_GPU_VULKAN)
#include "gpu/openxr/VulkanBinding.hpp"
#endif
#if defined(HAYLEN_GPU_DIRECT3D11)
#include "gpu/openxr/Direct3D11Binding.hpp"
#endif
#if defined(HAYLEN_GPU_DIRECT3D12)
#include "gpu/openxr/Direct3D12Binding.hpp"
#endif
#if defined(HAYLEN_GPU_OPENGL)
#include "gpu/openxr/OpenGlBinding.hpp"
#endif
#if defined(HAYLEN_GPU_OPENGLES)
#include "gpu/openxr/OpenGlEsBinding.hpp"
#endif

namespace haylen::gpu::openxr {

std::unique_ptr<Binding> Bindings::make(Api api) {
    switch (api) {
#if defined(HAYLEN_GPU_VULKAN)
    case Api::Vulkan:
        return std::make_unique<VulkanBinding>();
#endif
#if defined(HAYLEN_GPU_DIRECT3D11)
    case Api::Direct3D11:
        return std::make_unique<Direct3D11Binding>();
#endif
#if defined(HAYLEN_GPU_DIRECT3D12)
    case Api::Direct3D12:
        return std::make_unique<Direct3D12Binding>();
#endif
#if defined(HAYLEN_GPU_OPENGL)
    case Api::OpenGl:
        return std::make_unique<OpenGlBinding>();
#endif
#if defined(HAYLEN_GPU_OPENGLES)
    case Api::OpenGlEs:
        return std::make_unique<OpenGlEsBinding>();
#endif
    default:
        return nullptr;
    }
}

} // namespace haylen::gpu::openxr
