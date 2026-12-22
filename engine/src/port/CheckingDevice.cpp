#include "haylen/port/CheckingDevice.hpp"

#include "haylen/gpu/Devices.hpp"

namespace haylen::port {

std::unique_ptr<gpu::Device> CheckingDevice::create(gpu::Api api, gpu::Language language) {
    return gpu::Devices::createChecking(api, language);
}

} // namespace haylen::port
