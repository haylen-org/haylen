#include "gpu/DeviceOwner.hpp"

#include <utility>

namespace haylen::gpu {

DeviceOwner::DeviceOwner(std::unique_ptr<Device> made) noexcept : device(std::move(made)) {}

DeviceOwner::~DeviceOwner() {
    end();
}

void DeviceOwner::replace(std::unique_ptr<Device> next) {
    end();
    device = std::move(next);
}

std::size_t DeviceOwner::getKeptCount() noexcept {
    return getKept().size();
}

// The driver may still read the memory of a kept device while the process ends, so nothing destroys the list.
std::vector<std::unique_ptr<Device>>& DeviceOwner::getKept() {
    static auto& kept = *new std::vector<std::unique_ptr<Device>>();
    return kept;
}

void DeviceOwner::end() {
    if (device != nullptr && !device->finish()) {
        getKept().push_back(std::move(device));
    }

    device.reset();
}

} // namespace haylen::gpu
