#include "platform/android/AndroidHost.hpp"

#include "platform/Player.hpp"
#include "platform/android/AndroidRuntime.hpp"

namespace haylen::platform {

// The devices of Vulkan and OpenGL ES start during the call that creates them.
bool AndroidHost::prepareGpuDevice() {
    return true;
}

std::unique_ptr<gpu::Device> AndroidHost::createGpuDevice() {
    return Player::openGpuDevice(runtime.getGraphics());
}

} // namespace haylen::platform
