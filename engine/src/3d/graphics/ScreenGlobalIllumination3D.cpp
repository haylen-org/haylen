#include "haylen/3d/graphics/ScreenGlobalIllumination3D.hpp"

#include <cmath>
#include <format>
#include <optional>
#include <stdexcept>
#include <string>
#include <vector>

#include "3d/graphics/ScreenTrace3D.hpp"
#include "haylen/3d/graphics/Denoiser3D.hpp"
#include "haylen/graphics/Device.hpp"

namespace haylen::graphics3d {

// The tracer of the rays, made the first time a view runs the effect, and the options.
struct ScreenGlobalIllumination3D::State {
    State(graphics::Device& graphics, const Options& settings) : device(graphics), options(settings) {}

    graphics::Device& device;
    Options options;
    std::optional<ScreenTrace3D> trace;
};

void ScreenGlobalIllumination3D::Options::check() const {
    if (!(std::isfinite(distance) && distance > 0.0F)) {
        throw std::invalid_argument("The distance of the global illumination of the screen must be a number of meters above 0.");
    }

    if (!(std::isfinite(thickness) && thickness > 0.0F)) {
        throw std::invalid_argument("The thickness of the global illumination of the screen must be a number of meters above 0.");
    }

    Denoiser3D::Options{.history = history}.check();
}

ScreenGlobalIllumination3D::ScreenGlobalIllumination3D(graphics::Device& device) : ScreenGlobalIllumination3D(device, Options{}) {}

ScreenGlobalIllumination3D::ScreenGlobalIllumination3D(graphics::Device& device, const Options& options) {
    options.check();
    state = std::make_unique<State>(device, options);
}

ScreenGlobalIllumination3D::~ScreenGlobalIllumination3D() = default;

const ScreenGlobalIllumination3D::Options& ScreenGlobalIllumination3D::getOptions() const noexcept {
    return state->options;
}

void ScreenGlobalIllumination3D::setOptions(const Options& value) {
    value.check();
    state->options = value;
    if (state->trace) {
        state->trace->setDenoising({.history = value.history});
    }
}

// The rays run on the modern tier where the device draws into and filters half floats, which keep the light of the frame before, and elsewhere the surfaces keep the light of the sky.
ViewEffect3D::Support ScreenGlobalIllumination3D::getSupport(Tier3D tier, const gpu::Device::Capabilities& capabilities) const {
    if (tier != Tier3D::Modern) {
        return {.state = Support::State::Fallback, .reason = "The portable tier of the 3D renderer traces no global illumination of the screen, so surfaces take the indirect light of the sky, the ambient and hemisphere lights, alone."};
    }

    const gpu::Device::FormatSupport& support = capabilities.getFormat(kLightFormat);
    if (!(support.render && support.filter)) {
        return {.state = Support::State::Fallback, .reason = "This device draws into or filters no images of half floats, which the global illumination of the screen keeps the light of the frame before in, so surfaces take the indirect light of the sky alone."};
    }

    return {};
}

ViewEffect3D::Needs ScreenGlobalIllumination3D::getNeeds(Tier3D tier, const gpu::Device::Capabilities& capabilities) const {
    const bool traces = getSupport(tier, capabilities).state == Support::State::Supported;
    return {.motion = traces, .previousLight = traces};
}

ViewEffect3D::Outputs ScreenGlobalIllumination3D::getOutputs(Tier3D tier, const gpu::Device::Capabilities& capabilities) const {
    return {.indirect = getSupport(tier, capabilities).state == Support::State::Supported};
}

std::vector<std::string> ScreenGlobalIllumination3D::getTileChanges(int reach) const {
    return {std::format("Global illumination of the screen marches at most {} pixels from each pixel, so it misses the light that a longer ray would gather.", reach)};
}

// The rays reach no farther than the distance, and every surface takes them, however rough.
bool ScreenGlobalIllumination3D::render(const Surfaces& surfaces) {
    State& current = *state;
    if (!getOutputs(surfaces.tier, current.device.getGpu().getCapabilities()).indirect) {
        return false;
    }

    if (!current.trace) {
        current.trace.emplace(current.device, ScreenTrace3D::Source::Screen, true, Denoiser3D::Options{.history = current.options.history});
    }

    const Options& options = current.options;
    return current.trace->render(surfaces, {.distance = options.distance, .thickness = options.thickness, .roughness = 1.0F}, surfaces.indirect);
}

} // namespace haylen::graphics3d
