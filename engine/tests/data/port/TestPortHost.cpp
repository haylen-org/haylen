#include "TestPortHost.hpp"

#include "TestPortRuntime.hpp"

namespace haylen::platform {

bool TestPortHost::prepareGpuDevice() {
    return true;
}

std::unique_ptr<gpu::Device> TestPortHost::createGpuDevice() {
    return runtime.createDevice();
}

} // namespace haylen::platform
