#include "3d/graphics/ScreenPass3D.hpp"

#include <array>
#include <cstdint>
#include <format>
#include <optional>
#include <stdexcept>
#include <utility>
#include <vector>

#include "haylen/graphics/Device.hpp"
#include "haylen/graphics/FrameComposer.hpp"
#include "haylen/graphics/GpuObject.hpp"
#include "haylen/graphics/Shader.hpp"
#include "haylen/math/Rect2D.hpp"

namespace haylen::graphics3d {

std::uint64_t ScreenPass3D::getKey(std::uint64_t index, gpu::Device::PixelFormat format, gpu::Device::ColorMask channels, int views, Layering layering) noexcept {
    return index | (static_cast<std::uint64_t>(format) << 8U) | (static_cast<std::uint64_t>(channels) << 16U) | (static_cast<std::uint64_t>(views) << 24U) | (static_cast<std::uint64_t>(layering) << 28U);
}

gpu::Device::Blend ScreenPass3D::getBlend(Layering layering) noexcept {
    using Factor = gpu::Device::BlendFactor;
    switch (layering) {
    case Layering::Over:
        return {.enabled = true, .destinationColor = Factor::OneMinusSourceAlpha, .destinationAlpha = Factor::OneMinusSourceAlpha};
    case Layering::Under:
        return {.enabled = true, .sourceColor = Factor::OneMinusDestinationAlpha, .destinationColor = Factor::One, .sourceAlpha = Factor::OneMinusDestinationAlpha, .destinationAlpha = Factor::One};
    case Layering::Replace:
        break;
    }

    return {};
}

gpu::Device::Pipeline ScreenPass3D::getPipeline(graphics::Device& device, graphics::Shader& shader, std::uint64_t index, std::string_view program, gpu::Device::PixelFormat format, gpu::Device::ColorMask channels, int views, Layering layering) {
    const std::uint64_t key = getKey(index, format, channels, views, layering);
    if (const gpu::Device::Pipeline found = shader.findPipeline(key); found.isValid()) {
        return found;
    }

    const gpu::Device::ColorTarget color{.format = format, .writeMask = channels, .blend = getBlend(layering)};
    const graphics::Shader::Program& made = shader.getProgram(device, program, views);
    graphics::GpuObject<gpu::Device::Pipeline> pipeline = device.makePipeline({.program = made.program.get(), .colors = std::span(&color, 1), .label = program});
    return shader.keepPipeline(key, std::move(pipeline));
}

gpu::Device::Pipeline ScreenPass3D::getPipeline(graphics::Device& device, graphics::Shader& shader, std::uint64_t index, std::string_view program, std::span<const std::string_view> features, gpu::Device::PixelFormat format, gpu::Device::ColorMask channels, int views) {
    const std::uint64_t key = getKey(index, format, channels, views, Layering::Replace);
    if (const gpu::Device::Pipeline found = shader.findPipeline(key); found.isValid()) {
        return found;
    }

    return getPipeline(device, shader, index, getVariant(shader, program, features, views), format, channels, views);
}

std::string ScreenPass3D::getVariant(const graphics::Shader& shader, std::string_view program, std::span<const std::string_view> features, int views) {
    std::vector<std::string_view> wanted(features.begin(), features.end());
    if (views == gpu::Device::kMultiviewViews) {
        wanted.emplace_back("stereo");
    }

    std::optional<std::string> found = shader.findVariant(program, wanted);
    if (!found) {
        throw std::invalid_argument(std::format("The shader of the program \"{}\" of 3D views holds no variant that draws {} views. Keep the feature \"stereoViews\" in \"graphics3d.features\" of \"haylen.json\" for the views of two eyes of XR.", program, views));
    }

    return std::move(*found);
}

void ScreenPass3D::draw(graphics::Device& device, graphics::FrameComposer& composer, const gpu::Device::ColorAttachment& color, int width, int height, gpu::Device::Pipeline pipeline, const gpu::Device::Bindings& bindings, std::span<const std::byte> settings, std::string_view label, int views) {
    draw(device, composer, std::span(&color, 1), width, height, pipeline, bindings, settings, label, views);
}

void ScreenPass3D::draw(graphics::Device& device, graphics::FrameComposer& composer, std::span<const gpu::Device::ColorAttachment> colors, int width, int height, gpu::Device::Pipeline pipeline, const gpu::Device::Bindings& bindings, std::span<const std::byte> settings, std::string_view label, int views) {
    const Uniforms block{.slot = kSettingsBlock, .bytes = settings};
    const std::span<const Uniforms> uniforms = settings.empty() ? std::span<const Uniforms>() : std::span(&block, 1);
    drawInto(device, composer, colors, width, height, pipeline, bindings, uniforms, label, views);
}

void ScreenPass3D::drawUniforms(graphics::Device& device, graphics::FrameComposer& composer, const gpu::Device::ColorAttachment& color, int width, int height, gpu::Device::Pipeline pipeline, const gpu::Device::Bindings& bindings, std::span<const Uniforms> uniforms, std::string_view label, int views) {
    drawInto(device, composer, std::span(&color, 1), width, height, pipeline, bindings, uniforms, label, views);
}

// The images of effects are never turned, so the turn of the vertex stage is the identity.
void ScreenPass3D::drawInto(graphics::Device& device, graphics::FrameComposer& composer, std::span<const gpu::Device::ColorAttachment> colors, int width, int height, gpu::Device::Pipeline pipeline, const gpu::Device::Bindings& bindings, std::span<const Uniforms> uniforms, std::string_view label, int views) {
    gpu::Device& gpu = device.getGpu();
    composer.beginPass({.colors = colors, .label = label, .views = views});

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
