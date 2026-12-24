#include "gpu/ContractDeviceFactory.hpp"

#include <utility>

#include "gpu/ContractDevice.hpp"
#include "gpu/LentDeviceOptions.hpp"
#include "gpu/LentSurface.hpp"

namespace haylen::gpu {

ContractDeviceFactory::~ContractDeviceFactory() {
    client.release();
}

// The platform prepares a device before its window opens, and only a device with a window waits for it.
bool ContractDeviceFactory::prepare(const DeviceOptions& options) {
    const LentDeviceOptions lent(options, false);
    return client.prepare(lent.get());
}

std::unique_ptr<Device> ContractDeviceFactory::create(const std::optional<Surface>& surface, const DeviceOptions& options) {
    const LentDeviceOptions lent(options, !surface);
    if (!surface) {
        return std::make_unique<ContractDevice>(client.create({}, lent.get()), nullptr);
    }

    auto window = std::make_unique<LentSurface>(*surface);
    const GraphicsDeviceClient device = client.create(window->get(), lent.get());
    return std::make_unique<ContractDevice>(device, std::move(window));
}

} // namespace haylen::gpu
