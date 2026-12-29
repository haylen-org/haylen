#include "3d/graphics/WaterCaustics3D.hpp"

#include <cmath>
#include <numbers>
#include <span>
#include <utility>

#include "haylen/graphics/Device.hpp"
#include "haylen/graphics/FrameComposer.hpp"
#include "haylen/graphics/GpuObject.hpp"
#include "haylen/graphics/TextureResource.hpp"
#include "haylen/math/Math.hpp"
#include "haylen/math/Rect2D.hpp"

namespace haylen::graphics3d {

WaterCaustics3D::WaterCaustics3D(graphics::Device& device, graphics::Shader waterShader, int side, float area) : shader(std::move(waterShader)), size(side), length(static_cast<double>(area)) {
    target = device.createRenderTarget(side, side, {.filter = graphics::Texture::Filter::Linear, .colorSpace = graphics::Texture::ColorSpace::Linear}, {.colorFormats = {gpu::Device::PixelFormat::Rgba16Float}, .announcesLoss = false});
    for (std::size_t index = 0; index < kRipples.size(); ++index) {
        const float waves = std::hypot(kRipples[index][0], kRipples[index][1]);
        float* row = block.ripples.data() + index * 4;
        row[0] = kRipples[index][0];
        row[1] = kRipples[index][1];
        row[3] = kFold / (math::Math::kTau * waves);
    }

    block.grid = {static_cast<float>(kCells), static_cast<float>(kMargin), 0.0F, 0.0F};
}

bool WaterCaustics3D::holds(double time) const noexcept {
    return drawn == time && !target.getTexture().getResource()->isEmptied();
}

// Each ripple runs as fast as a wave of its length runs over deep water.
void WaterCaustics3D::draw(graphics::Device& device, graphics::FrameComposer& composer, double time) {
    constexpr double kTurn = 2.0 * std::numbers::pi;
    for (std::size_t index = 0; index < kRipples.size(); ++index) {
        const double waves = std::hypot(static_cast<double>(kRipples[index][0]), static_cast<double>(kRipples[index][1]));
        const double frequency = std::sqrt(static_cast<double>(math::Math::kStandardGravity) * kTurn * waves / length);
        block.ripples[index * 4 + 2] = static_cast<float>(std::fmod(static_cast<double>(index) - frequency * time, kTurn));
    }

    gpu::Device& gpu = device.getGpu();
    const gpu::Device::ColorAttachment color{.image = target.getTexture().getResource()->getImage(), .load = gpu::Device::Load::Clear};
    composer.beginPass({.colors = std::span(&color, 1), .label = "haylen-watercaustics3d-pass"});
    const float side = static_cast<float>(size);
    const math::Rect2D pixels{0.0F, 0.0F, side, side};
    gpu.applyViewport(pixels);
    gpu.applyScissor(pixels);
    gpu.applyPipeline(getPipeline(device));
    gpu.applyBindings({});
    gpu.applyUniforms(0, std::as_bytes(std::span(&block, 1)));
    const std::array<float, 4> look{side, 1.0F / kScale, 0.0F, 0.0F};
    gpu.applyUniforms(1, std::as_bytes(std::span(look)));
    constexpr int kSide = kCells + 2 * kMargin;
    gpu.draw(0, kSide * kSide * 6, 1);
    composer.endPass();
    drawn = time;
}

math::Vec2 WaterCaustics3D::getOffset(const math::DVec3& origin) const noexcept {
    const double across = origin.x / length;
    const double along = origin.z / length;
    return {static_cast<float>(across - std::floor(across)), static_cast<float>(along - std::floor(along))};
}

// The cells that lie over each other add their light.
gpu::Device::Pipeline WaterCaustics3D::getPipeline(graphics::Device& device) {
    constexpr std::uint64_t kKey = 1;
    if (const gpu::Device::Pipeline found = shader.findPipeline(kKey); found.isValid()) {
        return found;
    }

    using Factor = gpu::Device::BlendFactor;
    gpu::Device::ColorTarget color{.format = gpu::Device::PixelFormat::Rgba16Float};
    color.blend = {.enabled = true, .sourceColor = Factor::One, .destinationColor = Factor::One, .sourceAlpha = Factor::One, .destinationAlpha = Factor::One};
    const graphics::Shader::Program& program = shader.getProgram(device, "watercaustics3d");
    graphics::GpuObject<gpu::Device::Pipeline> made = device.makePipeline({.program = program.program.get(), .colors = std::span(&color, 1), .label = "haylen-watercaustics3d"});
    return shader.keepPipeline(kKey, std::move(made));
}

} // namespace haylen::graphics3d
