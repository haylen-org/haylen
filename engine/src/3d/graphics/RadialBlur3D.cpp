#include "haylen/3d/graphics/RadialBlur3D.hpp"

#include <array>
#include <cmath>
#include <format>
#include <span>
#include <stdexcept>
#include <string>

#include "3d/graphics/CameraEffect3D.hpp"
#include "3d/graphics/ScreenPass3D.hpp"
#include "haylen/graphics/Device.hpp"

namespace haylen::graphics3d {

struct RadialBlur3D::State {
    // The block of `radial3d`, laid out under the std140 rules, whose rows `camera3d.glsl` describes.
    struct Block {
        CameraEffect3D::Rows rows;
        std::array<float, 4> settings{};
        std::array<float, 4> center{};
    };

    State(graphics::Device& graphics, const Options& settings) : device(graphics), options(settings) {}

    graphics::Device& device;
    std::optional<graphics::Shader> shader;
    Options options;

    // The names of the variant of the program for passes of one view and of two views, which the effect finds once.
    std::array<std::string, 2> programs;
};

void RadialBlur3D::Options::check() const {
    const float most = mode == Mode::Spin ? 1.0F : 0.5F;
    if (!(std::isfinite(strength) && strength >= 0.0F && strength <= most)) {
        throw std::invalid_argument(mode == Mode::Spin ? "The strength of a radial blur that spins must be an angle from 0 to 1 radian." : "The strength of a radial blur that zooms must be a share from 0 to 0.5 of the way to its center.");
    }

    if (!(std::isfinite(center.x) && std::isfinite(center.y))) {
        throw std::invalid_argument("The center of a radial blur must be finite.");
    }

    if (samples < 4 || samples > 32) {
        throw std::invalid_argument("The samples of a radial blur must be from 4 to 32.");
    }
}

RadialBlur3D::RadialBlur3D(graphics::Device& device) : RadialBlur3D(device, Options{}) {}

RadialBlur3D::RadialBlur3D(graphics::Device& device, const Options& options) {
    options.check();
    state = std::make_unique<State>(device, options);
}

RadialBlur3D::~RadialBlur3D() = default;

const RadialBlur3D::Options& RadialBlur3D::getOptions() const noexcept {
    return state->options;
}

void RadialBlur3D::setOptions(const Options& value) {
    value.check();
    state->options = value;
}

PostEffect3D::Support RadialBlur3D::getSupport(Tier3D, const gpu::Device::Capabilities&) const {
    return {};
}

PostEffect3D::Needs RadialBlur3D::getNeeds(Tier3D, const gpu::Device::Capabilities&) const {
    return {};
}

PostEffect3D::Stage RadialBlur3D::getStage() const noexcept {
    return Stage::Lens;
}

void RadialBlur3D::checkSettings(const PostSettings3D& settings) const {
    checkOptions<Options>(settings);
}

bool RadialBlur3D::changesView(const PostSettings3D& settings) const {
    const Options& chosen = pickOptions(settings, state->options);
    return chosen.strength != 0.0F;
}

std::vector<std::string> RadialBlur3D::getTileChanges(int reach, const PostSettings3D& settings) const {
    if (reach <= 0 || pickOptions(settings, state->options).strength == 0.0F) {
        return {};
    }

    return {std::format("The radial blur moves a pixel by at most {} pixels.", reach)};
}

// A view of two eyes blurs each eye around the center in its own image, in passes of two views.
RadialBlur3D::Result RadialBlur3D::render(const Frame& frame) {
    State& current = *state;
    const Options& options = pickOptions(frame.settings, current.options);
    if (frame.reducedMotion || options.strength == 0.0F) {
        return {.light = frame.light, .additive = frame.additive, .settling = false};
    }

    graphics::Shader& shader = CameraEffect3D::loadShader(current.device, frame.shaders, current.shader);
    const State::Block block{
        .rows = CameraEffect3D::getRows(frame),
        .settings = {options.mode == Mode::Spin ? 0.0F : 1.0F, options.strength, static_cast<float>(options.samples), static_cast<float>(frame.tile.reach)},
        .center = {options.center.x, options.center.y, 0.0F, 0.0F},
    };

    gpu::Device::Bindings bindings;
    bindings.textures[0] = frame.light;
    bindings.samplers[0] = current.device.getSampler({.filter = graphics::Texture::Filter::Linear, .mipmaps = false});
    const auto views = static_cast<int>(frame.eyes.size());
    std::string& program = current.programs[views > 1 ? 1 : 0];
    if (program.empty()) {
        program = ScreenPass3D::getVariant(shader, "radial3d", {}, views);
    }

    const gpu::Device::Pipeline pipeline = ScreenPass3D::getPipeline(frame.composer, shader, program, frame.format, gpu::Device::ColorMask::All, views);
    const gpu::Device::ColorAttachment output{.image = frame.output, .load = gpu::Device::Load::DontCare};
    ScreenPass3D::draw(current.device, frame.composer, output, frame.width, frame.height, pipeline, bindings, std::as_bytes(std::span(&block, 1)), "haylen-radial3d-pass", views);
    if (!frame.additive.isValid()) {
        return {.light = frame.output, .settling = false};
    }

    bindings.textures[0] = frame.additive;
    const gpu::Device::ColorAttachment added{.image = frame.additiveOutput, .load = gpu::Device::Load::DontCare};
    ScreenPass3D::draw(current.device, frame.composer, added, frame.width, frame.height, pipeline, bindings, std::as_bytes(std::span(&block, 1)), "haylen-radial3d-added-pass", views);
    return {.light = frame.output, .additive = frame.additiveOutput, .settling = false};
}

} // namespace haylen::graphics3d
