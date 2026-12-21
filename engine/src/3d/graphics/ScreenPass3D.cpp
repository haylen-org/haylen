#include "3d/graphics/ScreenPass3D.hpp"

#include <array>
#include <cstdint>
#include <utility>

#include "haylen/graphics/Device.hpp"
#include "haylen/graphics/FrameComposer.hpp"
#include "haylen/graphics/GpuObject.hpp"
#include "haylen/graphics/Shader.hpp"
#include "haylen/math/Rect2D.hpp"

namespace haylen::graphics3d {

gpu::Device::Pipeline ScreenPass3D::getPipeline(graphics::Device& device, graphics::Shader& shader, std::size_t index, std::string_view program, gpu::Device::PixelFormat format, gpu::Device::ColorMask channels) {
    const std::uint64_t key = index | (static_cast<std::uint64_t>(format) << 8U) | (static_cast<std::uint64_t>(channels) << 16U);
    if (const gpu::Device::Pipeline found = shader.findPipeline(key); found.isValid()) {
        return found;
    }

    const gpu::Device::ColorTarget color{.format = format, .writeMask = channels};
    const graphics::Shader::Program& made = shader.getProgram(device, program);
    graphics::GpuObject<gpu::Device::Pipeline> pipeline = device.own(device.getGpu().makePipeline({.program = made.program.get(), .colors = std::span(&color, 1), .label = program}));
    return shader.keepPipeline(key, std::move(pipeline));
}

void ScreenPass3D::draw(graphics::Device& device, graphics::FrameComposer& composer, const gpu::Device::ColorAttachment& color, int width, int height, gpu::Device::Pipeline pipeline, const gpu::Device::Bindings& bindings, std::span<const std::byte> settings, std::string_view label) {
    const Uniforms block{.slot = kSettingsBlock, .bytes = settings};
    const std::span<const Uniforms> uniforms = settings.empty() ? std::span<const Uniforms>() : std::span(&block, 1);
    drawUniforms(device, composer, color, width, height, pipeline, bindings, uniforms, label);
}

// The images of effects are never turned, so the turn of the vertex stage is the identity.
void ScreenPass3D::drawUniforms(graphics::Device& device, graphics::FrameComposer& composer, const gpu::Device::ColorAttachment& color, int width, int height, gpu::Device::Pipeline pipeline, const gpu::Device::Bindings& bindings, std::span<const Uniforms> uniforms, std::string_view label) {
    gpu::Device& gpu = device.getGpu();
    composer.beginPass({.colors = std::span(&color, 1), .label = label});

    const math::Rect2D pixels{0.0F, 0.0F, static_cast<float>(width), static_cast<float>(height)};
    gpu.applyViewport(pixels);
    gpu.applyScissor(pixels);
    gpu.applyPipeline(pipeline);
    gpu.applyBindings(bindings);

    constexpr std::array<float, 4> kTurn{1.0F, 0.0F, 0.0F, 1.0F};
    gpu.applyUniforms(kTurnBlock, std::as_bytes(std::span(kTurn)));
    for (const Uniforms& block : uniforms) {
        gpu.applyUniforms(block.slot, block.bytes);
    }

    gpu.draw(0, 3, 1);
    composer.endPass();
}

} // namespace haylen::graphics3d
