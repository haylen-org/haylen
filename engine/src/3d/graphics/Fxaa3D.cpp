#include "haylen/3d/graphics/Fxaa3D.hpp"

#include <array>
#include <cmath>
#include <optional>
#include <span>
#include <stdexcept>
#include <string>
#include <vector>

#include "3d/graphics/ScreenPass3D.hpp"
#include "core/EmbeddedFiles.hpp"
#include "haylen/graphics/Device.hpp"
#include "haylen/graphics/Shader.hpp"
#include "haylen/graphics/Texture.hpp"

namespace haylen::graphics3d {

// The program of the method, which writes into the output image of each view.
struct Fxaa3D::State {
    // The block of the program, laid out under the std140 rules, whose rows `fxaa3d.glsl` describes.
    struct Block {
        std::array<float, 4> settings{};
        std::array<float, 4> size{};
    };

    State(graphics::Device& graphics, const Options& settings);

    void loadShader();

    graphics::Device& device;
    std::optional<graphics::Shader> shader;
    Options options;
};

Fxaa3D::State::State(graphics::Device& graphics, const Options& settings) : device(graphics), options(settings) {}

void Fxaa3D::Options::check() const {
    const bool thresholds = std::isfinite(edgeThreshold) && edgeThreshold >= 0.0F && edgeThreshold <= 1.0F && std::isfinite(edgeThresholdMin) && edgeThresholdMin >= 0.0F && edgeThresholdMin <= 1.0F;
    if (!thresholds) {
        throw std::invalid_argument("The edge thresholds of fast approximate antialiasing must be numbers from 0 to 1.");
    }

    if (!(std::isfinite(subpixel) && subpixel >= 0.0F && subpixel <= 1.0F)) {
        throw std::invalid_argument("The subpixel share of fast approximate antialiasing must be a number from 0 to 1.");
    }
}

void Fxaa3D::State::loadShader() {
    if (shader) {
        return;
    }

    shader = graphics::Shader::parse(core::EmbeddedFiles::getFxaa3DShader());
    shader->prepare(device);
}

Fxaa3D::Fxaa3D(graphics::Device& device) : Fxaa3D(device, Options{}) {}

Fxaa3D::Fxaa3D(graphics::Device& device, const Options& options) {
    options.check();
    state = std::make_unique<State>(device, options);
}

Fxaa3D::~Fxaa3D() = default;

const Fxaa3D::Options& Fxaa3D::getOptions() const noexcept {
    return state->options;
}

void Fxaa3D::setOptions(const Options& value) {
    value.check();
    state->options = value;
}

Antialiasing3D::Support Fxaa3D::getSupport(Tier3D, const gpu::Device::Capabilities&) const {
    return {};
}

Antialiasing3D::Needs Fxaa3D::getNeeds(Tier3D, const gpu::Device::Capabilities&) const {
    return {};
}

math::Vec2 Fxaa3D::getJitter(std::uint64_t) const {
    return {};
}

// The search along an edge reads at most 30 pixels away, well within the reach of a tile.
std::vector<std::string> Fxaa3D::getTileChanges(int) const {
    return {};
}

// The light of the view reads between its pixels across the edges into the output image of the view.
Antialiasing3D::Result Fxaa3D::render(const Frame& frame) {
    State& current = *state;
    current.loadShader();
    const auto width = static_cast<float>(frame.width);
    const auto height = static_cast<float>(frame.height);
    const State::Block block{
        .settings = {current.options.edgeThreshold, current.options.edgeThresholdMin, current.options.subpixel, frame.compresses ? 1.0F : 0.0F},
        .size = {width, height, 1.0F / width, 1.0F / height},
    };

    gpu::Device::Bindings bindings;
    bindings.textures[0] = frame.light;
    bindings.samplers[0] = current.device.getSampler({.filter = graphics::Texture::Filter::Linear, .mipmaps = false});
    const gpu::Device::ColorAttachment output{.image = frame.output, .load = gpu::Device::Load::DontCare};
    const gpu::Device::Pipeline pipeline = ScreenPass3D::getPipeline(current.device, *current.shader, 0, "fxaa3d", frame.format, gpu::Device::ColorMask::All);
    ScreenPass3D::draw(current.device, frame.composer, output, frame.width, frame.height, pipeline, bindings, std::as_bytes(std::span(&block, 1)), "haylen-fxaa3d-pass");
    return {.light = frame.output, .settling = false};
}

} // namespace haylen::graphics3d
