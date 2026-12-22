#include "runtime/openxr/DeviceProvider.hpp"

#include <utility>

#include "runtime/openxr/Runtime.hpp"

namespace haylen::platform::openxr {

bool DeviceProvider::prepare(const gpu::DeviceOptions& options) {
    return gpu::Devices::prepareUnder(api, *this, options);
}

std::unique_ptr<gpu::Device> DeviceProvider::create(const std::optional<gpu::Surface>& surface, const gpu::DeviceOptions& options) {
    std::shared_ptr<const gpu::DeviceRequirements> requirements = options.xrCompatible ? runtime.require(api) : nullptr;
    if (requirements == nullptr) {
        std::unique_ptr<gpu::Device> device = gpu::Devices::createUnder(api, *this, surface, options);
        runtime.setDeviceApi(std::nullopt);
        return device;
    }

    gpu::DeviceOptions required = options;
    required.requirements = std::move(requirements);
    std::unique_ptr<gpu::Device> device = gpu::Devices::createUnder(api, *this, surface, required);
    runtime.setDeviceApi(api);
    return device;
}

} // namespace haylen::platform::openxr
