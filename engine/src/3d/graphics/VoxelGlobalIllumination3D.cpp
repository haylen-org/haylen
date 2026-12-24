#include "haylen/3d/graphics/VoxelGlobalIllumination3D.hpp"

#include <cmath>
#include <format>
#include <optional>
#include <stdexcept>
#include <string>
#include <vector>

#include "3d/graphics/RadianceVolume3D.hpp"
#include "3d/graphics/ScreenTrace3D.hpp"
#include "haylen/3d/graphics/Denoiser3D.hpp"
#include "haylen/graphics/Device.hpp"

namespace haylen::graphics3d {

// The cones of the reflections and of the indirect light, made the first time a view runs the effect, and the options.
struct VoxelGlobalIllumination3D::State {
    State(graphics::Device& graphics, const Options& settings) : device(graphics), options(settings) {}

    graphics::Device& device;
    Options options;
    std::optional<ScreenTrace3D> reflections;
    std::optional<ScreenTrace3D> indirect;
};

void VoxelGlobalIllumination3D::Options::check() const {
    if (!(voxelSize >= kMinVoxelSize && voxelSize <= kMaxVoxelSize)) {
        throw std::invalid_argument(std::format("The size of the voxels of the global illumination must be a number of meters from {} to {}.", kMinVoxelSize, kMaxVoxelSize));
    }

    if (!(std::isfinite(centerDistance) && centerDistance >= 0.0F)) {
        throw std::invalid_argument("The distance from the camera to the middle of the voxels must be a number of meters from 0.");
    }

    if (!(std::isfinite(distance) && distance > 0.0F)) {
        throw std::invalid_argument("The distance of the global illumination of the voxels must be a number of meters above 0.");
    }

    if (!(roughnessFade >= 0.0F && roughnessFade <= 1.0F)) {
        throw std::invalid_argument("The roughness below which the reflections of the voxels fade must be a number from 0 to 1.");
    }

    Denoiser3D::Options{.history = history}.check();
}

VoxelGlobalIllumination3D::VoxelGlobalIllumination3D(graphics::Device& device) : VoxelGlobalIllumination3D(device, Options{}) {}

VoxelGlobalIllumination3D::VoxelGlobalIllumination3D(graphics::Device& device, const Options& options) {
    options.check();
    state = std::make_unique<State>(device, options);
}

VoxelGlobalIllumination3D::~VoxelGlobalIllumination3D() = default;

const VoxelGlobalIllumination3D::Options& VoxelGlobalIllumination3D::getOptions() const noexcept {
    return state->options;
}

void VoxelGlobalIllumination3D::setOptions(const Options& value) {
    value.check();
    const bool changesHistory = value.history != state->options.history;
    state->options = value;
    if (!changesHistory) {
        return;
    }

    // The denoisers start over with new options, while the volume may move with its camera in every frame.
    for (std::optional<ScreenTrace3D>* trace : {&state->reflections, &state->indirect}) {
        if (*trace) {
            (*trace)->setDenoising({.history = value.history});
        }
    }
}

ViewEffect3D::Support VoxelGlobalIllumination3D::getSupport(Tier3D tier, const gpu::Device::Capabilities& capabilities) const {
    if (tier != Tier3D::Modern) {
        return {.state = Support::State::Unsupported, .reason = "The portable tier of the 3D renderer holds no volume of voxels, so surfaces take their indirect light and their reflections from the sky, the probes and the light maps."};
    }

    const gpu::Device::FormatSupport& light = capabilities.getFormat(kLightFormat);
    if (!(RadianceVolume3D::canHold(capabilities) && light.render && light.filter)) {
        return {.state = Support::State::Unsupported, .reason = "This device runs no programs that fill a volume of voxels with the light of the world, so surfaces take their indirect light and their reflections from the sky, the probes and the light maps."};
    }

    return {};
}

ViewEffect3D::Needs VoxelGlobalIllumination3D::getNeeds(Tier3D tier, const gpu::Device::Capabilities& capabilities) const {
    const bool gathers = getSupport(tier, capabilities).state == Support::State::Supported;
    return {.motion = gathers, .voxelSize = gathers ? state->options.voxelSize : 0.0F, .voxelCenterDistance = state->options.centerDistance};
}

ViewEffect3D::Outputs VoxelGlobalIllumination3D::getOutputs(Tier3D tier, const gpu::Device::Capabilities& capabilities) const {
    const bool gathers = getSupport(tier, capabilities).state == Support::State::Supported;
    return {.reflections = gathers, .indirect = gathers};
}

// The cones go through the volume and never through the depth of the view, so a tile gathers what the whole view would.
std::vector<std::string> VoxelGlobalIllumination3D::getTileChanges(int) const {
    return {};
}

bool VoxelGlobalIllumination3D::render(const Surfaces& surfaces) {
    State& current = *state;
    if (!getOutputs(surfaces.tier, current.device.getGpu().getCapabilities()).indirect) {
        return false;
    }

    const Options& options = current.options;
    const Denoiser3D::Options denoising{.history = options.history};
    if (!current.reflections) {
        current.reflections.emplace(current.device, ScreenTrace3D::Source::Voxels, false, denoising);
        current.indirect.emplace(current.device, ScreenTrace3D::Source::Voxels, true, denoising);
    }

    const ScreenTrace3D::Settings settings{.distance = options.distance, .thickness = 0.0F, .roughness = options.roughnessFade};
    const bool reflecting = current.reflections->render(surfaces, settings, surfaces.reflections);
    const bool bouncing = current.indirect->render(surfaces, settings, surfaces.indirect);
    return reflecting || bouncing;
}

} // namespace haylen::graphics3d
