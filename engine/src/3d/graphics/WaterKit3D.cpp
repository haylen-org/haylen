#include "3d/graphics/WaterKit3D.hpp"

#include <utility>

#include "haylen/3d/graphics/Shaders3D.hpp"
#include "haylen/core/Log.hpp"
#include "haylen/graphics/Device.hpp"

namespace haylen::graphics3d {

WaterKit3D::WaterKit3D(graphics::Device& device, graphics::FrameComposer& composer, const Shaders3D& shaderPackages) : refusal(findRefusal(device.getGpu().getCapabilities())), shaders(&shaderPackages) {
    programs.emplace(device, composer, "waterwaves3d", getNames(), [this] { return shaders->get("waterwaves3d"); });
}

void WaterKit3D::stop() noexcept {
    programs.reset();
    shaders = nullptr;
}

std::optional<std::string> WaterKit3D::findRefusal(const gpu::Device::Capabilities& capabilities) {
    if (std::optional<std::string> missing = graphics::ComputePrograms::getRefusal(capabilities, {.storageBuffers = 2, .invocations = kWorkgroupSize})) {
        return missing;
    }

    if (capabilities.maxStorageImages < 2 || !capabilities.getFormat(gpu::Device::PixelFormat::Rgba16Float).storage) {
        return "the compute programs of this device write fewer than two images of half floats";
    }

    return std::nullopt;
}

std::vector<std::string_view> WaterKit3D::getNames() {
    std::vector<std::string_view> names;
    for (const auto& named : core::EnumNames<Program>::kNames) {
        names.push_back(named.first);
    }

    return names;
}

void WaterKit3D::noteLongWaves() {
    if (std::exchange(noted, true)) {
        return;
    }

    core::Log::warning("The water of 3D draws the long waves of its wind without the short ones, since {}.", *refusal);
}

// No frame waits for the read of the shaders, and every program is asked, so all of them compile side by side.
bool WaterKit3D::isReady() {
    shaders->preload();
    const bool ready = shaders->isLoaded() && programs->isReady();
    waiting = waiting || !ready;
    return ready;
}

void WaterKit3D::endFrame() noexcept {
    programs->endFrame();
    waited = std::exchange(waiting, false);
}

} // namespace haylen::graphics3d
