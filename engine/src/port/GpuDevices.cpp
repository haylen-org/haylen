#include "haylen/port/GpuDevices.hpp"

#include "gpu/Devices.hpp"

namespace haylen::port {

bool GpuDevices::prepare(gpu::Device::Api api, const gpu::DeviceOptions& options) {
    return gpu::Devices::prepare(api, options);
}

std::unique_ptr<gpu::Device> GpuDevices::create(gpu::Device::Api api, const std::optional<gpu::Surface>& surface, const gpu::DeviceOptions& options) {
    return gpu::Devices::create(api, surface, options);
}

std::unique_ptr<gpu::Device> GpuDevices::createChecking(gpu::Device::Api api, gpu::Device::Language language) {
    return gpu::Devices::createChecking(api, language);
}

std::string_view GpuDevices::getApiName(gpu::Device::Api api) noexcept {
    return gpu::Devices::getApiName(api);
}

} // namespace haylen::port
