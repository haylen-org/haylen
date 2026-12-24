#include "gpu/UnderDevice.hpp"

#include <utility>

namespace haylen::gpu {

UnderDevice::UnderDevice(std::unique_ptr<Device> lent, std::unique_ptr<ContractSurface> window) : device(std::move(lent)) {
    surfaces.emplace(kWindow, std::move(window));
}

// The receiver owns the lent object from here on and ends it with `release`.
GraphicsDeviceClient UnderDevice::lend(std::unique_ptr<Device> device, std::unique_ptr<ContractSurface> window) {
    auto* lent = new UnderDevice(std::move(device), std::move(window));
    return lent->getClient();
}

void UnderDevice::release() noexcept {
    delete this;
}

Device& UnderDevice::getDevice() const noexcept {
    return *device;
}

} // namespace haylen::gpu
