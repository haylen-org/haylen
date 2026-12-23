#include "graphics/TextureReads.hpp"

#include <algorithm>
#include <exception>
#include <span>
#include <utility>
#include <variant>

#include "core/EmbeddedFiles.hpp"
#include "gpu/ImageInfo.hpp"
#include "haylen/graphics/TextureResource.hpp"
#include "haylen/math/Rect2D.hpp"

namespace haylen::graphics {

void TextureReads::read(const Texture& texture, Device::TextureLayer place, Readbacks::TargetCallback done) {
    waiting.push_back({.texture = texture, .place = place, .done = std::move(done)});
}

// The list is taken first, since the callback of a read that fails may ask for another one.
void TextureReads::draw(Device& device, Readbacks& readbacks) {
    if (waiting.empty()) {
        return;
    }

    std::vector<Waiting> drawn = std::exchange(waiting, {});
    for (Waiting& entry : drawn) {
        const bool light = std::holds_alternative<Device::LightReadCallback>(entry.done);
        const bool floats = light && !fitsBytes(entry.texture.getFormat());
        try {
            const RenderTarget target = drawLayer(device, entry.texture, entry.place, floats);

            // Canvases leave colors multiplied by their alpha in the image of a render target, and any other texture holds its colors as they are.
            const TextureResource& resource = *entry.texture.getResource();
            const Readbacks::Pixels bytes = resource.isTarget() && !resource.isStorage() ? Readbacks::Pixels::Rendered : Readbacks::Pixels::Straight;
            readbacks.readTarget(target, std::move(entry.done), floats ? Readbacks::Pixels::FloatBits : bytes);
        } catch (const std::exception& error) {
            Readbacks::fail(entry.done, error.what());
        }
    }
}

void TextureReads::cancel() noexcept {
    waiting.clear();
}

void TextureReads::clear() noexcept {
    waiting.clear();
    shader.reset();
}

bool TextureReads::fitsBytes(gpu::Device::PixelFormat format) noexcept {
    switch (format) {
    case gpu::Device::PixelFormat::Rgb10A2:
    case gpu::Device::PixelFormat::Rg11B10Float:
    case gpu::Device::PixelFormat::R16Float:
    case gpu::Device::PixelFormat::Rg16Float:
    case gpu::Device::PixelFormat::Rgba16Float:
    case gpu::Device::PixelFormat::R32Float:
    case gpu::Device::PixelFormat::Rg32Float:
    case gpu::Device::PixelFormat::Rgba32Float:
    case gpu::Device::PixelFormat::Bc4Snorm:
    case gpu::Device::PixelFormat::Bc5Snorm:
    case gpu::Device::PixelFormat::Bc6hUfloat:
    case gpu::Device::PixelFormat::Bc6hFloat:
    case gpu::Device::PixelFormat::EacR11:
    case gpu::Device::PixelFormat::EacR11Snorm:
    case gpu::Device::PixelFormat::EacRg11:
    case gpu::Device::PixelFormat::EacRg11Snorm:
        return false;
    default:
        return gpu::ImageInfo::getCompression(format) != gpu::ImageInfo::Compression::AstcHdr;
    }
}

std::string_view TextureReads::getProgramName(gpu::Device::TextureType type, bool floats) noexcept {
    switch (type) {
    case gpu::Device::TextureType::Flat:
        return floats ? "flat_floats" : "flat";
    case gpu::Device::TextureType::Array:
        return floats ? "array_floats" : "array";
    case gpu::Device::TextureType::Volume:
        return floats ? "volume_floats" : "volume";
    case gpu::Device::TextureType::Cube:
        return floats ? "cube_floats" : "cube";
    case gpu::Device::TextureType::CubeArray:
        return floats ? "cubeArray_floats" : "cubeArray";
    }

    return "flat";
}

// One triangle covers a target of the size of the level, whose every pixel the program writes, so the pass keeps nothing of what the target held. The target and the pipeline are made before the pass opens, so a failure leaves no pass open.
RenderTarget TextureReads::drawLayer(Device& device, const Texture& texture, Device::TextureLayer place, bool floats) {
    const int width = std::max(1, texture.getWidth() >> place.mipLevel);
    const int height = std::max(1, texture.getHeight() >> place.mipLevel);
    const std::size_t count = floats ? kChannels : 1;
    RenderTarget target = device.createRenderTarget(width, height, {}, {.colors = std::vector(count, gpu::Device::PixelFormat::Rgba8)});
    const gpu::Device::Pipeline pipeline = getPipeline(device, texture.getType(), floats);

    std::array<gpu::Device::ColorAttachment, kChannels> colors{};
    for (std::size_t index = 0; index < count; ++index) {
        colors[index] = {.image = target.getColorAttachment(index), .load = gpu::Device::Load::DontCare};
    }

    gpu::Device& gpu = device.getGpu();
    gpu.beginPass({.colors = std::span(colors).first(count), .label = "haylen-texture-read"});

    const math::Rect2D area{0.0F, 0.0F, static_cast<float>(width), static_cast<float>(height)};
    gpu.applyViewport(area);
    gpu.applyScissor(area);
    gpu.applyPipeline(pipeline);

    gpu::Device::Bindings bindings;
    bindings.textures[kImageSlot] = texture.getResource()->getImage();
    bindings.samplers[kSamplerSlot] = device.getSampler({.filter = Texture::Filter::Nearest, .mipmaps = true});
    gpu.applyBindings(bindings);

    const bool decoded = gpu::ImageInfo::isSrgb(texture.getFormat());
    const PlaceParams params{.place = {static_cast<float>(place.mipLevel), static_cast<float>(place.layer), static_cast<float>(width), decoded ? 1.0F : 0.0F}};
    gpu.applyUniforms(kPlaceBlock, std::as_bytes(std::span(&params, 1)));

    // Only the images of a swapchain turn, so the positions of a render target stay as they are.
    const TurnParams turn{.turn = {1.0F, 0.0F, 0.0F, 1.0F}};
    gpu.applyUniforms(kTurnBlock, std::as_bytes(std::span(&turn, 1)));
    gpu.draw(0, 3, 1);
    gpu.endPass();
    return target;
}

// The targets hold 8 bits whatever the texture does, so one pipeline serves each kind of texture for its bytes and one for its floats. The program is made the first time that an app reads such a texture, since most apps read none.
gpu::Device::Pipeline TextureReads::getPipeline(Device& device, gpu::Device::TextureType type, bool floats) {
    if (!shader) {
        shader = Shader::parse(core::EmbeddedFiles::getTexelsShader());
    }

    const std::uint64_t key = static_cast<std::uint64_t>(type) * 2 + (floats ? 1 : 0);
    if (const gpu::Device::Pipeline found = shader->findPipeline(key); found.isValid()) {
        return found;
    }

    std::array<gpu::Device::ColorTarget, kChannels> colors{};
    colors.fill({.format = gpu::Device::PixelFormat::Rgba8});
    const Shader::Program& program = shader->getProgram(device, getProgramName(type, floats));
    GpuObject<gpu::Device::Pipeline> made = device.own(device.getGpu().makePipeline({.program = program.program.get(), .colors = std::span(colors).first(floats ? kChannels : 1), .label = "haylen-texture-read"}));
    return shader->keepPipeline(key, std::move(made));
}

} // namespace haylen::graphics
