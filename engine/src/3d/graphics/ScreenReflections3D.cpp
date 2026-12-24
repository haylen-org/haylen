#include "haylen/3d/graphics/ScreenReflections3D.hpp"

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
struct ScreenReflections3D::State {
    State(graphics::Device& graphics, const Options& settings) : device(graphics), options(settings) {}

    graphics::Device& device;
    Options options;
    std::optional<ScreenTrace3D> trace;
};

void ScreenReflections3D::Options::check() const {
    if (!(std::isfinite(distance) && distance > 0.0F)) {
        throw std::invalid_argument("The distance of the reflections of the screen must be a number of meters above 0.");
    }

    if (!(std::isfinite(thickness) && thickness > 0.0F)) {
        throw std::invalid_argument("The thickness of the reflections of the screen must be a number of meters above 0.");
    }

    if (!(maxRoughness >= 0.0F && maxRoughness <= 1.0F)) {
        throw std::invalid_argument("The most rough surface that the reflections of the screen reach must have a roughness from 0 to 1.");
    }

    Denoiser3D::Options{.history = history}.check();
}

ScreenReflections3D::ScreenReflections3D(graphics::Device& device) : ScreenReflections3D(device, Options{}) {}

ScreenReflections3D::ScreenReflections3D(graphics::Device& device, const Options& options) {
    options.check();
    state = std::make_unique<State>(device, options);
}

ScreenReflections3D::~ScreenReflections3D() = default;

const ScreenReflections3D::Options& ScreenReflections3D::getOptions() const noexcept {
    return state->options;
}

void ScreenReflections3D::setOptions(const Options& value) {
    value.check();
    state->options = value;
    if (state->trace) {
        state->trace->setDenoising({.history = value.history, .followsRoughness = true});
    }
}

// The rays take the light of the frame before in half floats, which the device must draw into and filter.
ViewEffect3D::Support ScreenReflections3D::getSupport(Tier3D, const gpu::Device::Capabilities& capabilities) const {
    const gpu::Device::FormatSupport& support = capabilities.getFormat(kLightFormat);
    if (!(support.render && support.filter)) {
        return {.state = Support::State::Unsupported, .reason = "This device draws into or filters no images of half floats, which the reflections of the screen keep the light of the frame before in, so surfaces reflect the sky alone."};
    }

    return {};
}

ViewEffect3D::Needs ScreenReflections3D::getNeeds(Tier3D, const gpu::Device::Capabilities&) const {
    return {.motion = true, .previousLight = true};
}

ViewEffect3D::Outputs ScreenReflections3D::getOutputs(Tier3D, const gpu::Device::Capabilities&) const {
    return {.reflections = true};
}

std::vector<std::string> ScreenReflections3D::getTileChanges(int reach) const {
    return {std::format("Reflections of the screen march at most {} pixels from each pixel, so they miss what a longer ray would meet.", reach)};
}

bool ScreenReflections3D::render(const Surfaces& surfaces) {
    State& current = *state;
    if (!current.trace) {
        current.trace.emplace(current.device, ScreenTrace3D::Source::Screen, false, Denoiser3D::Options{.history = current.options.history, .followsRoughness = true});
    }

    const Options& options = current.options;
    return current.trace->render(surfaces, {.distance = options.distance, .thickness = options.thickness, .roughness = options.maxRoughness}, surfaces.reflections);
}

} // namespace haylen::graphics3d
