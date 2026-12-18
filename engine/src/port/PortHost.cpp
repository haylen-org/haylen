#include "port/PortHost.hpp"

#include "haylen/platform/AudioOutputClient.hpp"
#include "platform/Player.hpp"
#include "platform/RuntimeServices.hpp"

namespace haylen::port {

std::unique_ptr<gpu::Device> PortHost::createGpuDevice() {
    return host->createGpuDevice();
}

bool PortHost::prepareGpuDevice() {
    return host->prepareGpuDevice();
}

// A port plays through the audio output it provides, and the mixer of a port without one keeps time without sound.
audio::Mixer::Setup PortHost::getAudioSetup() const {
    const platform::AudioOutputClient output = platform::RuntimeServices::find<platform::AudioOutputClient>(platform::Player::getKernel());
    const bool device = output.isPresent();
    return {.device = device, .keepsTime = !device, .output = output};
}

} // namespace haylen::port
