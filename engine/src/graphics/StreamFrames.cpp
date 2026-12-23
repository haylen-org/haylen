#include "graphics/StreamFrames.hpp"

#include <algorithm>
#include <span>
#include <utility>

#include "core/EmbeddedFiles.hpp"
#include "haylen/gpu/SurfaceTurn.hpp"
#include "haylen/graphics/Device.hpp"
#include "haylen/graphics/TextureResource.hpp"
#include "haylen/math/Rect2D.hpp"

namespace haylen::graphics {

gpu::Device::PixelFormat StreamFrames::getImageFormat(gpu::FrameFormat format) noexcept {
    return format == gpu::FrameFormat::P010 ? gpu::Device::PixelFormat::Rgba16Float : gpu::Device::PixelFormat::Rgba8;
}

// A newer frame of a texture replaces the one that waited, whose buffer goes back to its producer once the device destroys it, and the program starts preparing with the first frame.
void StreamFrames::queue(Device& device, const std::shared_ptr<TextureResource>& resource, GpuObject<gpu::Device::Image> frame) {
    if (!shader) {
        shader = Shader::parse(core::EmbeddedFiles::getStreamShader());
        shader->prepare(device);
    }

    const auto same = std::ranges::find_if(waiting, [&](const Conversion& conversion) { return conversion.texture.lock() == resource; });
    if (same != waiting.end()) {
        same->image = resource->getImage();
        same->frame = std::move(frame);
        return;
    }

    waiting.push_back({.texture = resource, .image = resource->getImage(), .frame = std::move(frame)});
}

// A texture that went, or that took another image since its frame arrived, converts nothing, and every frame goes to the graveyard once its conversion was recorded, so the device destroys it once the GPU read it.
void StreamFrames::convert(Device& device) {
    for (Conversion& conversion : waiting) {
        const std::shared_ptr<TextureResource> texture = conversion.texture.lock();
        if (texture != nullptr && texture->isFrame() && texture->getImage() == conversion.image) {
            draw(device, *texture, conversion.frame.get());
        }

        conversion.frame.reset();
    }

    waiting.clear();
}

void StreamFrames::clear() noexcept {
    waiting.clear();
    shader.reset();
}

// One triangle covers the image of the texture, whose every pixel the program writes, so the pass keeps nothing of what the image held. The pipeline is made before the pass opens, so a failure leaves no pass open.
void StreamFrames::draw(Device& device, const TextureResource& texture, gpu::Device::Image frame) {
    gpu::Device& gpu = device.getGpu();
    const gpu::Device::Pipeline pipeline = getPipeline(device, texture.getFormat());
    const gpu::Device::ColorAttachment attachment{.image = texture.getImage(), .load = gpu::Device::Load::DontCare};
    const gpu::Device::PassDesc pass{.colors = std::span(&attachment, 1), .label = "haylen-stream-frame"};
    gpu.beginPass(pass);
    device.noteWritten(pass);

    const math::Rect2D area{0.0F, 0.0F, static_cast<float>(texture.getWidth()), static_cast<float>(texture.getHeight())};
    gpu.applyViewport(area);
    gpu.applyScissor(area);
    gpu.applyPipeline(pipeline);

    gpu::Device::Bindings bindings;
    bindings.textures[kFrameSlot] = frame;
    bindings.samplers[kSamplerSlot] = device.getSampler({.filter = Texture::Filter::Linear});
    gpu.applyBindings(bindings);

    const gpu::SurfaceTurn::Matrix identity{1.0F, 0.0F, 0.0F, 0.0F, 0.0F, 1.0F, 0.0F, 0.0F, 0.0F, 0.0F, 1.0F, 0.0F, 0.0F, 0.0F, 0.0F, 1.0F};
    const gpu::SurfaceTurn::Matrix turned = gpu::SurfaceTurn::turnClip(identity, gpu.getPassTurns());
    const TurnParams turn{.turn = {turned[0], turned[1], turned[4], turned[5]}};
    gpu.applyUniforms(kTurnBlock, std::as_bytes(std::span(&turn, 1)));
    gpu.draw(0, 3, 1);
    gpu.endPass();
}

// The program writes the colors of the frame as they are into an image of either format, so one pipeline serves each format.
gpu::Device::Pipeline StreamFrames::getPipeline(Device& device, gpu::Device::PixelFormat format) {
    const auto key = static_cast<std::uint64_t>(format);
    if (const gpu::Device::Pipeline found = shader->findPipeline(key); found.isValid()) {
        return found;
    }

    const gpu::Device::ColorTarget color{.format = format};
    const Shader::Program& program = shader->getProgram(device, "stream");
    GpuObject<gpu::Device::Pipeline> made = device.makePipeline({.program = program.program.get(), .colors = std::span(&color, 1), .label = "haylen-stream-frame"});
    return shader->keepPipeline(key, std::move(made));
}

} // namespace haylen::graphics
