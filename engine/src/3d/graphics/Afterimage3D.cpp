#include "haylen/3d/graphics/Afterimage3D.hpp"

#include <array>
#include <cmath>
#include <cstddef>
#include <optional>
#include <span>
#include <stdexcept>
#include <string_view>

#include "3d/graphics/ScreenPass3D.hpp"
#include "haylen/graphics/Device.hpp"
#include "haylen/graphics/Shader.hpp"
#include "haylen/graphics/Texture.hpp"

namespace haylen::graphics3d {

// The program of the effect and the time that the view of each slot held still.
struct Afterimage3D::State {
    // The times of the persistence after which nothing of a trail is left on a screen.
    static constexpr float kFadeTimes = 4.0F;

    State(graphics::Device& graphics, const Options& settings) : device(graphics), options(settings) {}

    [[nodiscard]] float& getStillTime(std::size_t view);
    void fade(const Frame& frame, const EffectImages3D::Turns& trail, gpu::Device::Image light, float share, std::string_view label);

    graphics::Device& device;
    std::optional<graphics::Shader> shader;
    Options options;
    std::vector<float> stillTimes;
};

void Afterimage3D::Options::check() const {
    if (!(persistence > 0.0F && persistence <= 10.0F)) {
        throw std::invalid_argument("The persistence of an afterimage must be above 0 and at most 10 seconds.");
    }
}

float& Afterimage3D::State::getStillTime(std::size_t view) {
    if (view >= stillTimes.size()) {
        stillTimes.resize(view + 1);
    }

    return stillTimes[view];
}

void Afterimage3D::State::fade(const Frame& frame, const EffectImages3D::Turns& trail, gpu::Device::Image light, float share, std::string_view label) {
    const std::array<float, 4> settings{share, 0.0F, 0.0F, 0.0F};
    const auto views = static_cast<int>(frame.eyes.size());

    gpu::Device::Bindings bindings;
    bindings.textures[0] = light;
    bindings.samplers[0] = device.getSampler({.filter = graphics::Texture::Filter::Nearest, .mipmaps = false});
    bindings.textures[1] = trail.previous;
    bindings.samplers[1] = bindings.samplers[0];
    const gpu::Device::Pipeline pipeline = ScreenPass3D::getPipeline(frame.composer, *shader, "afterimage3d", {}, frame.format, gpu::Device::ColorMask::All, views);
    const gpu::Device::ColorAttachment output{.image = trail.current, .load = gpu::Device::Load::DontCare};
    ScreenPass3D::draw(device, frame.composer, output, frame.width, frame.height, pipeline, bindings, std::as_bytes(std::span(&settings, 1)), label, views);
}

Afterimage3D::Afterimage3D(graphics::Device& device) : Afterimage3D(device, Options{}) {}

Afterimage3D::Afterimage3D(graphics::Device& device, const Options& options) {
    options.check();
    state = std::make_unique<State>(device, options);
}

Afterimage3D::~Afterimage3D() = default;

const Afterimage3D::Options& Afterimage3D::getOptions() const noexcept {
    return state->options;
}

void Afterimage3D::setOptions(const Options& value) {
    value.check();
    state->options = value;
}

PostEffect3D::Support Afterimage3D::getSupport(Tier3D, const gpu::Device::Capabilities&) const {
    return {};
}

PostEffect3D::Needs Afterimage3D::getNeeds(Tier3D, const gpu::Device::Capabilities&) const {
    return {};
}

PostEffect3D::Stage Afterimage3D::getStage() const noexcept {
    return Stage::Display;
}

void Afterimage3D::checkSettings(const PostSettings3D& settings) const {
    checkOptions<Options>(settings);
}

std::vector<std::string> Afterimage3D::getTileChanges(int, const PostSettings3D&) const {
    return {};
}

// A view without the frame before draws its light into the image of the trail alone, and a view that holds still settles once the trail is gone.
Afterimage3D::Result Afterimage3D::render(const Frame& frame) {
    State& current = *state;
    const Options& options = pickOptions(frame.settings, current.options);
    if (frame.reducedMotion) {
        return {.light = frame.light, .additive = frame.additive, .settling = false};
    }

    if (!current.shader) {
        current.shader = frame.shaders.get("afterimage3d");
        current.shader->prepare(current.device);
    }

    // A view that starts to keep added light starts both trails over, so the two fade the same frames.
    const bool adds = frame.additive.isValid();
    const EffectImages3D::Shape shape{.width = frame.width, .height = frame.height, .eyes = static_cast<int>(frame.eyes.size()), .format = frame.format};
    const EffectImages3D::Turns light = frame.images.getTurns("light", shape);
    const EffectImages3D::Turns added = adds ? frame.images.getTurns("added", shape) : EffectImages3D::Turns{};
    const bool holds = light.filled && added.filled == adds;
    const float share = holds ? std::pow(0.1F, frame.seconds / options.persistence) : 0.0F;
    float& stillTime = current.getStillTime(frame.view);
    stillTime = !holds ? options.persistence * State::kFadeTimes : frame.stillFrames == 0 ? 0.0F : stillTime + frame.seconds;
    current.fade(frame, light, frame.light, share, "haylen-afterimage3d-pass");
    if (adds) {
        current.fade(frame, added, frame.additive, share, "haylen-afterimage3d-added-pass");
    }

    return {.light = light.current, .additive = added.current, .settling = stillTime < options.persistence * State::kFadeTimes};
}

} // namespace haylen::graphics3d
