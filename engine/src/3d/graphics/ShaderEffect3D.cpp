#include "haylen/3d/graphics/ShaderEffect3D.hpp"

#include <cmath>
#include <cstddef>
#include <format>
#include <optional>
#include <stdexcept>
#include <utility>

#include "haylen/graphics/Device.hpp"
#include "haylen/graphics/Texture.hpp"

namespace haylen::graphics3d {

struct ShaderEffect3D::State {
    State(graphics::Device& graphics, Program settings) : device(graphics), program(std::move(settings)) {}

    graphics::Device& device;
    Program program;
    std::optional<PostMaterial3D> material;
};

ShaderEffect3D::ShaderEffect3D(graphics::Device& device, Program program) : state(std::make_unique<State>(device, std::move(program))) {}

ShaderEffect3D::~ShaderEffect3D() = default;

PostEffect3D::Support ShaderEffect3D::getSupport(Tier3D, const gpu::Device::Capabilities&) const {
    return {};
}

PostEffect3D::Needs ShaderEffect3D::getNeeds(Tier3D, const gpu::Device::Capabilities&) const {
    return state->program.needs;
}

PostEffect3D::Stage ShaderEffect3D::getStage() const noexcept {
    return state->program.stage;
}

std::vector<std::string> ShaderEffect3D::getTileChanges(int, const PostSettings3D&) const {
    return {};
}

PostMaterial3D& ShaderEffect3D::prepareMaterial(const Frame& frame) {
    if (!state->material) {
        const Program& program = state->program;
        state->material.emplace(state->device, PostMaterial3D::Options{.shader = frame.shaders.get(program.package), .stage = program.stage, .passes = program.passes});
    }

    return *state->material;
}

ShaderEffect3D::Result ShaderEffect3D::draw(const Frame& frame) {
    PostMaterial3D& material = prepareMaterial(frame);
    return material.draw(frame, material.getValues());
}

ShaderEffect3D::Result ShaderEffect3D::keep(const Frame& frame) noexcept {
    return {.light = frame.light, .additive = frame.additive, .settling = false};
}

std::array<float, 4> ShaderEffect3D::encodeOutput(const Frame& frame, const math::Color& color) noexcept {
    const math::Color encoded = frame.camera.outputColorSpace == graphics::Texture::ColorSpace::Linear ? color.getLinear() : color;
    return {encoded.r, encoded.g, encoded.b, encoded.a};
}

std::array<float, 4> ShaderEffect3D::encodeLight(const Frame& frame, const math::Color& color) noexcept {
    const math::Color linear = color.getLinear();
    std::array<float, 4> light{linear.r, linear.g, linear.b, linear.a};
    if (frame.compresses) {
        for (std::size_t channel = 0; channel < 3; ++channel) {
            light[channel] /= 1.0F + light[channel];
        }
    }

    return light;
}

void ShaderEffect3D::checkColor(const math::Color& color, std::string_view name) {
    if (!(std::isfinite(color.r) && std::isfinite(color.g) && std::isfinite(color.b) && std::isfinite(color.a))) {
        throw std::invalid_argument(std::format("The {} must be a color of finite numbers.", name));
    }
}

float ShaderEffect3D::getReach(const Frame& frame) noexcept {
    return std::floor(static_cast<float>(frame.tile.reach) * static_cast<float>(frame.width) / frame.eyes.front().reconstruction.size[0]);
}

} // namespace haylen::graphics3d
