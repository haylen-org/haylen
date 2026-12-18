#include "port/PortHost.hpp"

namespace haylen::port {

std::unique_ptr<gpu::Device> PortHost::createGpuDevice() {
    return host->createGpuDevice();
}

bool PortHost::prepareGpuDevice() {
    return host->prepareGpuDevice();
}

} // namespace haylen::port
