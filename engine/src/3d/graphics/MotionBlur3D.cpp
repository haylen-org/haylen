#include "haylen/3d/graphics/MotionBlur3D.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <format>
#include <optional>
#include <span>
#include <stdexcept>
#include <string>

#include "3d/graphics/CameraEffect3D.hpp"
#include "3d/graphics/ScreenPass3D.hpp"
#include "haylen/graphics/Device.hpp"

namespace haylen::graphics3d {

struct MotionBlur3D::State {
    // The block of `motion3d`, laid out under the std140 rules, whose rows `camera3d.glsl` describes.
    struct Block {
        CameraEffect3D::Rows rows;
        std::array<float, 4> settings{};
        std::array<float, 4> motion{};
    };

    State(graphics::Device& graphics, const Options& settings) : device(graphics), options(settings) {}

    graphics::Device& device;
    std::optional<graphics::Shader> shader;
    Options options;
};

void MotionBlur3D::Options::check() const {
    if (!(std::isfinite(intensity) && intensity >= 0.0F && intensity <= 1.0F)) {
        throw std::invalid_argument("The intensity of a motion blur must be a share from 0 to 1 of the motion of a frame.");
    }

    if (!(std::isfinite(maxLength) && maxLength >= 0.0F && maxLength <= 0.25F)) {
        throw std::invalid_argument("The most length of a motion blur must be a share from 0 to 0.25 of the height of the image.");
    }

    if (samples < 4 || samples > 32) {
        throw std::invalid_argument("The samples of a motion blur must be from 4 to 32.");
    }
}

MotionBlur3D::MotionBlur3D(graphics::Device& device) : MotionBlur3D(device, Options{}) {}

MotionBlur3D::MotionBlur3D(graphics::Device& device, const Options& options) {
    options.check();
    state = std::make_unique<State>(device, options);
}

MotionBlur3D::~MotionBlur3D() = default;

const MotionBlur3D::Options& MotionBlur3D::getOptions() const noexcept {
    return state->options;
}

void MotionBlur3D::setOptions(const Options& value) {
    value.check();
    state->options = value;
}

PostEffect3D::Support MotionBlur3D::getSupport(Tier3D, const gpu::Device::Capabilities& capabilities) const {
    if (!capabilities.getFormat(ViewEffect3D::kMotionFormat).render) {
        return {.state = Support::State::Unsupported, .reason = "This device draws into no images of half floats, which hold the motion that a motion blur follows, so views show what moves sharp."};
    }

    return {};
}

PostEffect3D::Needs MotionBlur3D::getNeeds(Tier3D, const gpu::Device::Capabilities&) const {
    return {.motion = true};
}

PostEffect3D::Stage MotionBlur3D::getStage() const noexcept {
    return Stage::Lens;
}

void MotionBlur3D::checkSettings(const PostSettings3D& settings) const {
    checkOptions<Options>(settings);
}

std::vector<std::string> MotionBlur3D::getTileChanges(int reach, const PostSettings3D&) const {
    if (reach <= 0) {
        return {};
    }

    return {std::format("The motion blur spreads a pixel over at most {} pixels.", reach * 2)};
}

// A pixel reads the light on both sides of it along half its motion each, so the bound of a tile holds for each half. A view of two eyes blurs both eyes at once, each along its own motion.
MotionBlur3D::Result MotionBlur3D::render(const Frame& frame) {
    State& current = *state;
    const Options& options = pickOptions(frame.settings, current.options);
    if (frame.reducedMotion || options.intensity == 0.0F) {
        return {.light = frame.light, .additive = frame.additive, .settling = false};
    }

    graphics::Shader& shader = CameraEffect3D::loadShader(current.device, frame.shaders, current.shader);
    const float longest = options.maxLength * static_cast<float>(frame.tile.height);
    const float bounded = frame.tile.reach > 0 ? std::min(longest, static_cast<float>(frame.tile.reach) * 2.0F) : longest;
    const std::array<float, 4>& view = frame.eyes.front().reconstruction.size;
    const float across = view[0] / static_cast<float>(frame.width);
    const float down = view[1] / static_cast<float>(frame.height);
    const State::Block block{.rows = CameraEffect3D::getRows(frame), .settings = {options.intensity, bounded, static_cast<float>(options.samples), 0.0F}, .motion = {across, down, 1.0F / across, 1.0F / down}};

    gpu::Device::Bindings bindings;
    bindings.textures[0] = frame.light;
    bindings.samplers[0] = current.device.getSampler({.filter = graphics::Texture::Filter::Linear, .mipmaps = false});
    bindings.textures[1] = frame.motion;
    bindings.samplers[1] = current.device.getSampler({.filter = graphics::Texture::Filter::Nearest, .mipmaps = false});
    const int views = CameraEffect3D::getViews(frame);
    const gpu::Device::Pipeline pipeline = ScreenPass3D::getPipeline(current.device, shader, 4, "motion3d", {}, frame.format, gpu::Device::ColorMask::All, views);
    const gpu::Device::ColorAttachment output{.image = frame.output, .load = gpu::Device::Load::DontCare};
    ScreenPass3D::draw(current.device, frame.composer, output, frame.width, frame.height, pipeline, bindings, std::as_bytes(std::span(&block, 1)), "haylen-motion3d-pass", views);
    if (!frame.additive.isValid()) {
        return {.light = frame.output, .settling = false};
    }

    bindings.textures[0] = frame.additive;
    const gpu::Device::ColorAttachment added{.image = frame.additiveOutput, .load = gpu::Device::Load::DontCare};
    ScreenPass3D::draw(current.device, frame.composer, added, frame.width, frame.height, pipeline, bindings, std::as_bytes(std::span(&block, 1)), "haylen-motion3d-added-pass", views);
    return {.light = frame.output, .additive = frame.additiveOutput, .settling = false};
}

} // namespace haylen::graphics3d
