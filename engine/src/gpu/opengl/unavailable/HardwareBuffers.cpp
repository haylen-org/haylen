#include "gpu/opengl/HardwareBuffers.hpp"

namespace haylen::gpu::opengl {

// The windows of Windows, Linux and the web take every frame through the swap of the context, whose compositors take no buffers of the app in a transaction of the window.
struct HardwareBuffers::Functions {};

HardwareBuffers::HardwareBuffers(Context&) {}

HardwareBuffers::~HardwareBuffers() = default;

bool HardwareBuffers::isSupported() const noexcept {
    return false;
}

HardwareBuffers::Buffer HardwareBuffers::make(int, int) {
    return {};
}

void HardwareBuffers::destroy(const Buffer&) noexcept {}

int HardwareBuffers::makeFence() {
    return -1;
}

void HardwareBuffers::waitFence(int) {}

void HardwareBuffers::closeFence(int) noexcept {}

} // namespace haylen::gpu::opengl
