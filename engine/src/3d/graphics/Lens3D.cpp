#include "haylen/3d/graphics/Lens3D.hpp"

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

struct Lens3D::State {
    // The block of `lens3d`, laid out under the std140 rules, whose rows `camera3d.glsl` describes.
    struct Block {
        CameraEffect3D::Rows rows;
        std::array<float, 4> lens{};
        std::array<float, 4> vignette{};
        std::array<float, 4> grain{};
    };

    // The grain takes a new seed in every frame from a cycle this long, which keeps the seed exact as a float.
    static constexpr std::uint64_t kSeedCycle = 4096;

    State(graphics::Device& graphics, const Options& settings) : device(graphics), options(settings) {}

    graphics::Device& device;
    std::optional<graphics::Shader> shader;
    Options options;

    // The names of the variant of the program for passes of one view and of two views, which the effect finds once.
    std::array<std::string, 2> programs;
};

void Lens3D::Options::check() const {
    const std::array values{chromaticAberration, distortion, sharpen, vignette, vignetteSmoothness, vignetteRoundness, grain, grainSize};
    for (const float value : values) {
        if (!std::isfinite(value)) {
            throw std::invalid_argument("Every option of a lens must be a finite number.");
        }
    }

    if (chromaticAberration < 0.0F || chromaticAberration > 0.1F) {
        throw std::invalid_argument("The chromatic aberration of a lens must be a share from 0 to 0.1 of half the height of the image.");
    }

    if (distortion < -0.9F || distortion > 0.9F) {
        throw std::invalid_argument("The distortion of a lens must be from -0.9 to 0.9.");
    }

    const bool shares = sharpen >= 0.0F && sharpen <= 1.0F && vignette >= 0.0F && vignette <= 1.0F && vignetteRoundness >= 0.0F && vignetteRoundness <= 1.0F && grain >= 0.0F && grain <= 1.0F;
    if (!shares) {
        throw std::invalid_argument("The sharpening, the vignette, the roundness of the vignette and the grain of a lens must be shares from 0 to 1.");
    }

    if (vignetteSmoothness <= 0.0F || vignetteSmoothness > 1.0F) {
        throw std::invalid_argument("The smoothness of the vignette of a lens must be a share above 0 and of at most 1.");
    }

    if (grainSize < 1.0F) {
        throw std::invalid_argument("The grain size of a lens must be 1 pixel or more.");
    }
}

Lens3D::Lens3D(graphics::Device& device) : Lens3D(device, Options{}) {}

Lens3D::Lens3D(graphics::Device& device, const Options& options) {
    options.check();
    state = std::make_unique<State>(device, options);
}

Lens3D::~Lens3D() = default;

const Lens3D::Options& Lens3D::getOptions() const noexcept {
    return state->options;
}

void Lens3D::setOptions(const Options& value) {
    value.check();
    state->options = value;
}

PostEffect3D::Support Lens3D::getSupport(Tier3D, const gpu::Device::Capabilities&) const {
    return {};
}

PostEffect3D::Needs Lens3D::getNeeds(Tier3D, const gpu::Device::Capabilities&) const {
    return {};
}

PostEffect3D::Stage Lens3D::getStage() const noexcept {
    return Stage::Lens;
}

void Lens3D::checkSettings(const PostSettings3D& settings) const {
    checkOptions<Options>(settings);
}

bool Lens3D::changesView(const PostSettings3D& settings) const {
    const Options& chosen = pickOptions(settings, state->options);
    return chosen.chromaticAberration != 0.0F || chosen.distortion != 0.0F || chosen.sharpen != 0.0F || chosen.vignette != 0.0F || chosen.grain != 0.0F;
}

std::vector<std::string> Lens3D::getTileChanges(int reach, const PostSettings3D& settings) const {
    const Options& options = pickOptions(settings, state->options);
    if (reach <= 0 || (options.distortion == 0.0F && options.chromaticAberration == 0.0F)) {
        return {};
    }

    return {std::format("The distortion and the chromatic aberration of the lens move a pixel by at most {} pixels.", reach)};
}

// The bend scales the image so it fills the view: an image that bulges out reads the farthest at its corners, which then show its corners, and one that pinches in at the middles of its nearest edges, which then show those middles. A view of two eyes draws the lens of each eye around the middle of its own image, in passes of two views.
Lens3D::Result Lens3D::render(const Frame& frame) {
    State& current = *state;
    graphics::Shader& shader = CameraEffect3D::loadShader(current.device, frame.shaders, current.shader);
    const Options& options = pickOptions(frame.settings, current.options);
    const float aspect = static_cast<float>(frame.tile.width) / static_cast<float>(frame.tile.height);
    const float nearestEdge = std::min(aspect * aspect, 1.0F) / (aspect * aspect + 1.0F);
    const float scale = options.distortion < 0.0F ? 1.0F / (1.0F - options.distortion) : 1.0F + options.distortion * nearestEdge;
    const auto seed = frame.reducedMotion ? 0.0F : static_cast<float>(frame.frame % State::kSeedCycle);
    const State::Block block{
        .rows = CameraEffect3D::getRows(frame),
        .lens = {options.chromaticAberration, options.distortion, scale, options.sharpen},
        .vignette = {options.vignette, options.vignetteSmoothness, options.vignetteRoundness, 0.0F},
        .grain = {options.grain, options.grainSize, seed, static_cast<float>(frame.tile.reach)},
    };

    gpu::Device::Bindings bindings;
    bindings.textures[0] = frame.light;
    bindings.samplers[0] = current.device.getSampler({.filter = graphics::Texture::Filter::Linear, .mipmaps = false});
    const auto views = static_cast<int>(frame.eyes.size());
    std::string& program = current.programs[views > 1 ? 1 : 0];
    if (program.empty()) {
        program = ScreenPass3D::getVariant(shader, "lens3d", {}, views);
    }

    const gpu::Device::Pipeline pipeline = ScreenPass3D::getPipeline(frame.composer, shader, program, frame.format, gpu::Device::ColorMask::All, views);
    const gpu::Device::ColorAttachment output{.image = frame.output, .load = gpu::Device::Load::DontCare};
    ScreenPass3D::draw(current.device, frame.composer, output, frame.width, frame.height, pipeline, bindings, std::as_bytes(std::span(&block, 1)), "haylen-lens3d-pass", views);
    if (!frame.additive.isValid()) {
        return {.light = frame.output, .settling = options.grain > 0.0F && !frame.reducedMotion};
    }

    bindings.textures[0] = frame.additive;
    const gpu::Device::ColorAttachment added{.image = frame.additiveOutput, .load = gpu::Device::Load::DontCare};
    ScreenPass3D::draw(current.device, frame.composer, added, frame.width, frame.height, pipeline, bindings, std::as_bytes(std::span(&block, 1)), "haylen-lens3d-added-pass", views);
    return {.light = frame.output, .additive = frame.additiveOutput, .settling = options.grain > 0.0F && !frame.reducedMotion};
}

} // namespace haylen::graphics3d
