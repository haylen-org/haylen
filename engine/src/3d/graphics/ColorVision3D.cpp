#include "haylen/3d/graphics/ColorVision3D.hpp"

#include <array>
#include <optional>
#include <span>

#include "3d/graphics/ScreenPass3D.hpp"
#include "haylen/graphics/Device.hpp"
#include "haylen/graphics/Shader.hpp"
#include "haylen/graphics/Texture.hpp"

namespace haylen::graphics3d {

struct ColorVision3D::State {
    // The block of the program, laid out under the std140 rules, whose rows `colorvision3d.glsl` describes.
    struct Block {
        std::array<std::array<float, 4>, 3> rows{};
    };

    State(graphics::Device& graphics, const Options& settings) : device(graphics), options(settings) {}

    graphics::Device& device;
    std::optional<graphics::Shader> shader;
    Options options;
};

ColorVision3D::ColorVision3D(graphics::Device& device) : ColorVision3D(device, Options{}) {}

ColorVision3D::ColorVision3D(graphics::Device& device, const Options& options) : state(std::make_unique<State>(device, options)) {}

ColorVision3D::~ColorVision3D() = default;

const ColorVision3D::Options& ColorVision3D::getOptions() const noexcept {
    return state->options;
}

void ColorVision3D::setOptions(const Options& value) {
    state->options = value;
}

PostEffect3D::Support ColorVision3D::getSupport(Tier3D, const gpu::Device::Capabilities&) const {
    return {};
}

PostEffect3D::Needs ColorVision3D::getNeeds(Tier3D, const gpu::Device::Capabilities&) const {
    return {};
}

PostEffect3D::Stage ColorVision3D::getStage() const noexcept {
    return Stage::Display;
}

void ColorVision3D::checkSettings(const PostSettings3D& settings) const {
    checkOptions<Options>(settings);
}

bool ColorVision3D::changesView(const PostSettings3D& settings) const {
    const Options& chosen = pickOptions(settings, state->options);
    return chosen.vision != graphics::ColorVision::Kind::Normal;
}

std::vector<std::string> ColorVision3D::getTileChanges(int, const PostSettings3D&) const {
    return {};
}

// A view of two eyes changes both eyes in passes of two views, and the added light of a view that keeps it takes the same matrix.
ColorVision3D::Result ColorVision3D::render(const Frame& frame) {
    State& current = *state;
    const Options& options = pickOptions(frame.settings, current.options);
    if (options.vision == graphics::ColorVision::Kind::Normal) {
        return {.light = frame.light, .additive = frame.additive, .settling = false};
    }

    if (!current.shader) {
        current.shader = frame.shaders.get("colorvision3d");
        current.shader->prepare(current.device);
    }

    const graphics::ColorVision::Matrix matrix = graphics::ColorVision::getMatrix(options.vision, options.correct);
    State::Block block;
    for (std::size_t row = 0; row < matrix.size(); ++row) {
        block.rows[row] = {matrix[row][0], matrix[row][1], matrix[row][2], 0.0F};
    }

    gpu::Device::Bindings bindings;
    bindings.textures[0] = frame.light;
    bindings.samplers[0] = current.device.getSampler({.filter = graphics::Texture::Filter::Nearest, .mipmaps = false});
    const auto views = static_cast<int>(frame.eyes.size());
    const gpu::Device::Pipeline pipeline = ScreenPass3D::getPipeline(frame.composer, *current.shader, "colorvision3d", {}, frame.format, gpu::Device::ColorMask::All, views);
    const gpu::Device::ColorAttachment output{.image = frame.output, .load = gpu::Device::Load::DontCare};
    ScreenPass3D::draw(current.device, frame.composer, output, frame.width, frame.height, pipeline, bindings, std::as_bytes(std::span(&block, 1)), "haylen-colorvision3d-pass", views);
    if (!frame.additive.isValid()) {
        return {.light = frame.output, .settling = false};
    }

    bindings.textures[0] = frame.additive;
    const gpu::Device::ColorAttachment added{.image = frame.additiveOutput, .load = gpu::Device::Load::DontCare};
    ScreenPass3D::draw(current.device, frame.composer, added, frame.width, frame.height, pipeline, bindings, std::as_bytes(std::span(&block, 1)), "haylen-colorvision3d-added-pass", views);
    return {.light = frame.output, .additive = frame.additiveOutput, .settling = false};
}

} // namespace haylen::graphics3d
