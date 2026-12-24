#include "haylen/3d/graphics/PostMaterial3D.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <format>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "3d/graphics/MaterialPasses3D.hpp"
#include "haylen/3d/graphics/Parameters3D.hpp"

namespace haylen::graphics3d {

// The passes of the material, its values and the values that each slot drew last, which tell an effect of the scene when its light changed.
struct PostMaterial3D::State {
    // The values that a slot of a view drew last, with the digest of the parameters of the scene and of the camera that its shader reads.
    struct Drawn {
        graphics::ShaderValues values;
        std::uint64_t parameters = 0;
    };

    static constexpr MaterialPasses3D::Kind kKind{.name = "a post material", .library = "haylen/3d/post3d.glsl", .firstOwnBlock = 2, .firstOwnTexture = 5};

    State(graphics::Device& graphics, Options settings) : options(std::move(settings)), passes(graphics, options.shader, options.passes, kKind) {}

    Options options;
    MaterialPasses3D passes;
    graphics::ShaderValues values;
    std::vector<Drawn> drawn;
};

PostMaterial3D::PostMaterial3D(graphics::Device& device, Options options) : state(std::make_unique<State>(device, std::move(options))) {}

PostMaterial3D::~PostMaterial3D() = default;

const PostMaterial3D::Options& PostMaterial3D::getOptions() const noexcept {
    return state->options;
}

void PostMaterial3D::set(std::string_view name, std::span<const float> values) {
    Parameters3D::checkMaterialUniform(state->options.shader, name);
    state->values.set(state->options.shader, name, values);
}

void PostMaterial3D::set(std::string_view name, math::Color value) {
    Parameters3D::checkMaterialUniform(state->options.shader, name);
    state->values.set(state->options.shader, name, value);
}

void PostMaterial3D::setTexture(std::string_view name, graphics::Texture texture) {
    state->values.setTexture(state->options.shader, name, std::move(texture));
}

void PostMaterial3D::setValues(graphics::ShaderValues values) {
    values.check(state->options.shader);
    Parameters3D::checkMaterialValues(state->options.shader, values);
    state->values = std::move(values);
}

const graphics::ShaderValues& PostMaterial3D::getValues() const noexcept {
    return state->values;
}

// A material that reads the motion of the view runs only on a device that draws the image of motion.
PostEffect3D::Support PostMaterial3D::getSupport(Tier3D tier, const gpu::Device::Capabilities& capabilities) const {
    if (getNeeds(tier, capabilities).motion && !capabilities.getFormat(ViewEffect3D::kMotionFormat).render) {
        return {.state = Support::State::Unsupported, .reason = "It reads the motion of the view, and this device draws no image of the format of motion."};
    }

    return {};
}

PostEffect3D::Needs PostMaterial3D::getNeeds(Tier3D, const gpu::Device::Capabilities&) const {
    MaterialPasses3D& passes = state->passes;
    return {.depth = passes.declares(MaterialPasses3D::kDepthSlot), .normals = passes.declares(MaterialPasses3D::kNormalsSlot), .motion = passes.declares(MaterialPasses3D::kMotionSlot)};
}

PostEffect3D::Stage PostMaterial3D::getStage() const noexcept {
    return state->options.stage;
}

void PostMaterial3D::checkSettings(const PostSettings3D& settings) const {
    if (settings.empty()) {
        return;
    }

    const Settings& values = settings.get<Settings>();
    const graphics::Shader& shader = state->options.shader;
    if (values.shader != shader) {
        throw std::invalid_argument(std::format("The values that the camera gives the post material of the shader \"{}\" are for another shader.", shader.getName()));
    }

    values.values.check(shader);
    Parameters3D::checkMaterialValues(shader, values.values);
}

std::vector<std::string> PostMaterial3D::getTileChanges(int reach, const PostSettings3D&) const {
    if (reach <= 0) {
        return {};
    }

    return {std::format("The post material of the shader \"{}\" reads its image within the {} pixels around each tile, so a shader that reads farther shows the edges of the tiles.", state->options.shader.getName(), reach)};
}

PostMaterial3D::Result PostMaterial3D::render(const Frame& frame) {
    return draw(frame, frame.settings.empty() ? state->values : frame.settings.get<Settings>().values);
}

PostMaterial3D::Result PostMaterial3D::draw(const Frame& frame, const graphics::ShaderValues& values) {
    State& current = *state;
    const std::array<MaterialPasses3D::ViewImage, 3> images{{{.slot = MaterialPasses3D::kDepthSlot, .image = frame.depth}, {.slot = MaterialPasses3D::kNormalsSlot, .image = frame.normals}, {.slot = MaterialPasses3D::kMotionSlot, .image = frame.motion}}};
    const MaterialPasses3D::Frame drawing{
        .composer = frame.composer,
        .passImages = frame.images,
        .width = frame.width,
        .height = frame.height,
        .format = frame.format,
        .eyes = frame.eyes,
        .farDepth = frame.farDepth,
        .exposure = frame.exposure,
        .pixelsPerPoint = frame.pixelsPerPoint,
        .compresses = frame.compresses,
        .tile = frame.tile,
        .images = images,
        .blocks = {},
    };
    const std::uint64_t parameters = current.passes.pack(values, frame.camera.parameters, frame.parameters);
    current.passes.draw(drawing, values, frame.light, {.image = frame.output, .width = frame.width, .height = frame.height, .format = frame.format}, "haylen-post-material3d-pass");
    if (frame.additive.isValid()) {
        current.passes.draw(drawing, values, frame.additive, {.image = frame.additiveOutput, .width = frame.width, .height = frame.height, .format = frame.format}, "haylen-post-material3d-added-pass");
    }

    // An effect of the scene that changes the light of a still view, such as after new values, lets the antialiasing gather its frames again.
    if (current.drawn.size() <= frame.view) {
        current.drawn.resize(frame.view + 1);
    }

    State::Drawn& drawn = current.drawn[frame.view];
    const bool changed = drawn.values != values || drawn.parameters != parameters;
    if (changed) {
        drawn.values = values;
        drawn.parameters = parameters;
    }

    return {.light = frame.output, .additive = frame.additive.isValid() ? frame.additiveOutput : gpu::Device::Image{}, .settling = changed && current.options.stage == Stage::Scene};
}

} // namespace haylen::graphics3d
