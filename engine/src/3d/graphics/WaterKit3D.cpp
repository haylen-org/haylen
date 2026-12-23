#include "3d/graphics/WaterKit3D.hpp"

#include <format>
#include <utility>

#include "3d/graphics/DeviceSupport3D.hpp"
#include "haylen/3d/graphics/Shaders3D.hpp"
#include "haylen/core/Log.hpp"
#include "haylen/graphics/Device.hpp"

namespace haylen::graphics3d {

WaterKit3D::WaterKit3D(graphics::Device& device, graphics::FrameComposer& composer, const Shaders3D& shaderPackages) : refusals({findDetailRefusal(device.getGpu().getCapabilities()), findWakeRefusal(device.getGpu().getCapabilities()), std::nullopt, findCausticsRefusal(device.getGpu().getCapabilities()), findUnderwaterRefusal(device.getGpu().getCapabilities())}), screenRefusal(findScreenRefusal(device.getGpu().getCapabilities())), mirrorRefusal(findMirrorRefusal(device.getGpu().getCapabilities())), maxTextureSize(device.getGpu().getCapabilities().maxImageSize), shaders(&shaderPackages) {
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

std::optional<std::string> WaterKit3D::findCausticsRefusal(const gpu::Device::Capabilities& capabilities) {
    const gpu::Device::FormatSupport& support = capabilities.getFormat(gpu::Device::PixelFormat::Rgba16Float);
    if (support.blend && support.filter) {
        return std::nullopt;
    }

    return "The water draws no caustics, since this device blends into no texture of half floats that it filters, which gathers their light.";
}

std::optional<std::string> WaterKit3D::findUnderwaterRefusal(const gpu::Device::Capabilities& capabilities) {
    if (DeviceSupport3D(capabilities).samplesDepth()) {
        return std::nullopt;
    }

    return "A camera under the water sees as through air, since this device samples no depth of the views, which tells how far the light comes through the water.";
}

std::vector<std::string_view> WaterKit3D::getNames() {
    std::vector<std::string_view> names;
    for (const auto& named : core::EnumNames<Program>::kNames) {
        names.push_back(named.first);
    }

    return names;
}

std::string_view WaterKit3D::findScreenRefusal(const gpu::Device::Capabilities& capabilities) {
    const DeviceSupport3D support(capabilities);
    if (support.getShadowFormat().has_value() && support.samplesDepth()) {
        return {};
    }

    return "The water mirrors the sky alone, since this device draws no surfaces that transmit light, which read the view that the reflections of the screen search. Set \"reflections\" to \"planar\".";
}

std::string_view WaterKit3D::findMirrorRefusal(const gpu::Device::Capabilities& capabilities) {
    const gpu::Device::FormatSupport& support = capabilities.getFormat(gpu::Device::PixelFormat::Rgba16Float);
    if (support.blend && support.filter) {
        return {};
    }

    return "The water mirrors the sky alone, since this device blends into no texture of half floats that it filters, which holds the light of the world that the water mirrors.";
}

void WaterKit3D::noteReflections(std::string_view refusal) {
    if (!std::exchange(noted[static_cast<std::size_t>(Water3D::Feature::Reflections)], true)) {
        core::Log::warning("{}", refusal);
    }
}

void WaterKit3D::noteOutshone() {
    if (!std::exchange(outshoneNoted, true)) {
        core::Log::warning("{}", kOutshone);
    }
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

bool WaterKit3D::hasShaders() {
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

WaterCaustics3D WaterKit3D::makeCaustics(int side, float area) const {
    return {programs->getDevice(), shaders->get("watercaustics3d"), side, area};
}

void WaterKit3D::endFrame() noexcept {
    programs->endFrame();
    waited = std::exchange(waiting, false);
}

} // namespace haylen::graphics3d
