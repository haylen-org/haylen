#include "gpu/BuiltInDevices.hpp"

#include "gpu/AdapterPreference.hpp"

#if defined(HAYLEN_GPU_PORT)
#include "haylen/port/Device.hpp"
#endif
#if defined(HAYLEN_GPU_METAL)
#include "gpu/metal/Device.hpp"
#endif
#if defined(HAYLEN_GPU_DIRECT3D12)
#include "gpu/d3d12/Device.hpp"
#endif
#if defined(HAYLEN_GPU_DIRECT3D11)
#include "gpu/d3d11/Device.hpp"
#endif
#if defined(HAYLEN_GPU_VULKAN)
#include "gpu/vulkan/Device.hpp"
#endif
#if defined(HAYLEN_GPU_WEBGPU)
#include "gpu/webgpu/Device.hpp"
#endif
#if defined(HAYLEN_GPU_OPENGL) || defined(HAYLEN_GPU_OPENGLES) || defined(HAYLEN_GPU_WEBGL2)
#include "gpu/opengl/Device.hpp"
#endif

namespace haylen::gpu {

bool BuiltInDevices::Provider::prepare(const DeviceOptions& options) {
    AdapterPreference::request(options.adapter == DeviceOptions::Adapter::LowPower);
    return request == nullptr || request(options);
}

std::unique_ptr<Device> BuiltInDevices::Provider::create(const std::optional<Surface>& surface, const DeviceOptions& options) {
    return make(surface, options);
}

std::unique_ptr<Devices::Provider> BuiltInDevices::make(Provider::Create factory, Provider::Request request) {
    return std::make_unique<Provider>(factory, request);
}

std::unique_ptr<Devices::Provider> BuiltInDevices::find(Device::Api api) {
    switch (api) {
#if defined(HAYLEN_GPU_PORT)
    case Device::Api::Port:
        return make(&port::Device::create);
#endif
#if defined(HAYLEN_GPU_METAL)
    case Device::Api::Metal:
        return make(&metal::Device::create);
#endif
#if defined(HAYLEN_GPU_DIRECT3D12)
    case Device::Api::Direct3D12:
        return make(&d3d12::Device::create);
#endif
#if defined(HAYLEN_GPU_DIRECT3D11)
    case Device::Api::Direct3D11:
        return make(&d3d11::Device::create);
#endif
#if defined(HAYLEN_GPU_VULKAN)
    case Device::Api::Vulkan:
        return make(&vulkan::Device::create);
#endif
#if defined(HAYLEN_GPU_WEBGPU)
    case Device::Api::WebGpu:
        return make(&webgpu::Device::create, &webgpu::Device::prepare);
#endif
#if defined(HAYLEN_GPU_OPENGL)
    case Device::Api::OpenGl:
        return make([](const std::optional<Surface>& surface, const DeviceOptions& options) { return opengl::Device::create(Device::Api::OpenGl, surface, options); });
#endif
#if defined(HAYLEN_GPU_OPENGLES)
    case Device::Api::OpenGlEs:
        return make([](const std::optional<Surface>& surface, const DeviceOptions& options) { return opengl::Device::create(Device::Api::OpenGlEs, surface, options); });
#endif
#if defined(HAYLEN_GPU_WEBGL2)
    case Device::Api::WebGl2:
        return make([](const std::optional<Surface>& surface, const DeviceOptions& options) { return opengl::Device::create(Device::Api::WebGl2, surface, options); });
#endif
    default:
        return nullptr;
    }
}

} // namespace haylen::gpu
