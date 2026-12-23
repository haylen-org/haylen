#include "3d/graphics/WaterKit3D.hpp"

#include <format>
#include <utility>

#include "haylen/3d/graphics/Shaders3D.hpp"
#include "haylen/core/Log.hpp"
#include "haylen/graphics/Device.hpp"

namespace haylen::graphics3d {

WaterKit3D::WaterKit3D(graphics::Device& device, graphics::FrameComposer& composer, const Shaders3D& shaderPackages) : refusals({findDetailRefusal(device.getGpu().getCapabilities()), findWakeRefusal(device.getGpu().getCapabilities())}), shaders(&shaderPackages) {
    programs.emplace(device, composer, "waterwaves3d", getNames(), [this] { return shaders->get("waterwaves3d"); });
}

void WaterKit3D::stop() noexcept {
    programs.reset();
    shaders = nullptr;
}

std::optional<std::string> WaterKit3D::findDetailRefusal(const gpu::Device::Capabilities& capabilities) {
    std::optional<std::string> missing = graphics::ComputePrograms::getRefusal(capabilities, {.storageBuffers = 2, .invocations = kWorkgroupSize});
    if (!missing && (capabilities.maxStorageImages < 2 || !capabilities.getFormat(gpu::Device::PixelFormat::Rgba16Float).storage)) {
        missing = "the compute programs of this device write fewer than two images of half floats";
    }

    return missing ? std::optional(std::format("The water draws the long waves of its wind without the short ones, since {}.", *missing)) : std::nullopt;
}

std::optional<std::string> WaterKit3D::findWakeRefusal(const gpu::Device::Capabilities& capabilities) {
    const gpu::Device::FormatSupport& support = capabilities.getFormat(gpu::Device::PixelFormat::Rgba16Float);
    if (support.render && support.filter) {
        return std::nullopt;
    }

    return "The water sinks under what pushes it without a wake, since this device draws into no texture of half floats that it filters.";
}

std::vector<std::string_view> WaterKit3D::getNames() {
    std::vector<std::string_view> names;
    for (const auto& named : core::EnumNames<Program>::kNames) {
        names.push_back(named.first);
    }

    return names;
}

void WaterKit3D::noteRefusal(Water3D::Feature feature) {
    const auto place = static_cast<std::size_t>(feature);
    if (!std::exchange(noted[place], true)) {
        core::Log::warning("{}", *refusals[place]);
    }
}

// No frame waits for the read of the shaders, and every program is asked, so all of them compile side by side.
bool WaterKit3D::isReady() {
    shaders->preload();
    const bool ready = shaders->isLoaded() && programs->isReady();
    waiting = waiting || !ready;
    return ready;
}

bool WaterKit3D::isWakeReady() {
    shaders->preload();
    const bool ready = shaders->isLoaded();
    waiting = waiting || !ready;
    return ready;
}

graphics::TextureSimulation WaterKit3D::makeWake(int side) const {
    graphics::Texture::Options sampling{.filter = graphics::Texture::Filter::Linear, .colorSpace = graphics::Texture::ColorSpace::Linear, .announcesLoss = false};
    sampling.setWrap(graphics::Texture::Wrap::Clamp);
    graphics::TextureSimulation::State state{.name = "wake", .format = gpu::Device::PixelFormat::Rgba16Float, .sampling = sampling};
    return {programs->getComposer(), {.shader = shaders->get("waterwake3d"), .width = side, .height = side, .states = {std::move(state)}}};
}

void WaterKit3D::endFrame() noexcept {
    programs->endFrame();
    waited = std::exchange(waiting, false);
}

} // namespace haylen::graphics3d
