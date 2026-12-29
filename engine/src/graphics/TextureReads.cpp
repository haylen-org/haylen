#include "graphics/TextureReads.hpp"

#include <algorithm>
#include <exception>
#include <format>
#include <span>
#include <stdexcept>
#include <utility>
#include <variant>

#include "core/EmbeddedFiles.hpp"
#include "gpu/ImageInfo.hpp"
#include "haylen/core/Failure.hpp"
#include "haylen/core/FailureList.hpp"
#include "haylen/graphics/FrameComposer.hpp"
#include "haylen/graphics/TextureResource.hpp"
#include "haylen/math/Rect2D.hpp"

namespace haylen::graphics {

void TextureReads::read(const Texture& texture, Device::TextureLayer place, Readbacks::TargetCallback done) {
    waiting.push_back({.texture = texture, .place = place, .done = std::move(done)});
}

// The list is taken first, since the callback of a read that fails may ask for another one, and a callback that fails keeps no other read from the readbacks.
void TextureReads::draw(Device& device, Readbacks& readbacks) {
    if (waiting.empty()) {
        return;
    }

    core::FailureList failures;
    std::vector<Waiting> drawn = std::exchange(waiting, {});
    for (Waiting& entry : drawn) {
        const bool light = std::holds_alternative<Device::LightReadCallback>(entry.done);
        const bool floats = light && !gpu::ImageInfo::fitsBytes(entry.texture.getFormat());
        try {
            const RenderTarget target = drawLayer(device, entry.texture, entry.place, floats);

            const Readbacks::Pixels bytes = entry.texture.getResource()->isPremultiplied() ? Readbacks::Pixels::Rendered : Readbacks::Pixels::Straight;
            readbacks.readTarget(target, std::move(entry.done), floats ? Readbacks::Pixels::FloatBits : bytes);
        } catch (const std::exception& error) {
            failures.attempt([&entry, &error] { Readbacks::fail(entry.done, core::Failure::from(error)); });
        }
    }

    failures.raise();
}

void TextureReads::failAll(const std::string& reason, core::FailureList& failures) {
    for (Waiting& entry : std::exchange(waiting, {})) {
        failures.attempt([&entry, &reason] { Readbacks::fail(entry.done, {.message = reason}); });
    }
}

void TextureReads::cancel() noexcept {
    waiting.clear();
}

void TextureReads::clear() noexcept {
    waiting.clear();
    shader.reset();
}

// Each program takes the name of the kind of texture that it reads, and its variants the names of their features after it.
std::string TextureReads::getProgramName(gpu::Device::TextureType type, Output output) {
    const std::string_view name = core::EnumNames<gpu::Device::TextureType>::name(type);
    switch (output) {
    case Output::Bytes:
        break;
    case Output::Floats:
        return std::format("{}_floats", name);
    case Output::Picture:
        return std::format("{}_view", name);
    case Output::DepthPicture:
        return std::format("{}_view_depth", name);
    }

    return std::string(name);
}

bool TextureReads::holdsLight(gpu::Device::PixelFormat format) noexcept {
    switch (format) {
    case gpu::Device::PixelFormat::Rg11B10Float:
    case gpu::Device::PixelFormat::Rgba16Float:
    case gpu::Device::PixelFormat::Rgba32Float:
    case gpu::Device::PixelFormat::Bc6hUfloat:
    case gpu::Device::PixelFormat::Bc6hFloat:
        return true;
    default:
        return gpu::ImageInfo::isSrgb(format) || gpu::ImageInfo::getCompression(format) == gpu::ImageInfo::Compression::AstcHdr;
    }
}

TextureDisplay::Channels TextureReads::getChannels(const Texture& texture) noexcept {
    switch (texture.getFormat()) {
    case gpu::Device::PixelFormat::R8:
    case gpu::Device::PixelFormat::R16Float:
    case gpu::Device::PixelFormat::R32Float:
    case gpu::Device::PixelFormat::Bc4:
    case gpu::Device::PixelFormat::Bc4Snorm:
    case gpu::Device::PixelFormat::EacR11:
    case gpu::Device::PixelFormat::EacR11Snorm:
        return TextureDisplay::Channels::Red;
    default:
        break;
    }

    if (gpu::ImageInfo::isDepth(texture.getFormat())) {
        return TextureDisplay::Channels::Red;
    }

    return texture.getResource()->isTarget() ? TextureDisplay::Channels::Rgb : TextureDisplay::Channels::Rgba;
}

// A streamed texture may have let go of the level since the app asked for it, which the callback then hears.
// The target and the pipeline are made before the pass opens, so a failure leaves no pass open.
RenderTarget TextureReads::drawLayer(Device& device, const Texture& texture, Device::TextureLayer place, bool floats) {
    if (place.mipLevel < texture.getResource()->getLoadedLevel()) {
        throw std::runtime_error(std::format("The texture \"{}\" let go of the level {} before the frame read it.", texture.getLabel(), place.mipLevel));
    }

    const int width = std::max(1, texture.getWidth() >> place.mipLevel);
    const int height = std::max(1, texture.getHeight() >> place.mipLevel);
    const std::size_t count = floats ? kChannels : 1;
    RenderTarget target = device.createRenderTarget(width, height, {.filter = Texture::Filter::Nearest}, {.colorFormats = std::vector(count, gpu::Device::PixelFormat::Rgba8), .announcesLoss = false});
    const gpu::Device::Pipeline pipeline = getPipeline(device, texture.getType(), floats ? Output::Floats : Output::Bytes);

    std::array<gpu::Device::ColorAttachment, kChannels> colors{};
    for (std::size_t index = 0; index < count; ++index) {
        colors[index] = {.image = target.getColorAttachment(index), .load = gpu::Device::Load::DontCare};
    }

    drawPass(device, texture, place, pipeline, std::span(colors).first(count), true);
    return target;
}

void TextureReads::copyLayer(Device& device, const Texture& texture, Device::TextureLayer place, gpu::Device::Image image, gpu::Device::PixelFormat format) {
    const gpu::Device::ColorAttachment color{.image = image, .mipLevel = place.mipLevel, .load = gpu::Device::Load::DontCare};
    drawPass(device, texture, place, getCopyPipeline(device, texture.getType(), format), std::span(&color, 1), false);
}

// One triangle covers the attachments, whose every pixel the program writes, so the pass keeps nothing of what they held.
void TextureReads::drawPass(Device& device, const Texture& texture, Device::TextureLayer place, gpu::Device::Pipeline pipeline, std::span<const gpu::Device::ColorAttachment> colors, bool encoded) {
    const int width = std::max(1, texture.getWidth() >> place.mipLevel);
    const int height = std::max(1, texture.getHeight() >> place.mipLevel);
    gpu::Device& gpu = device.getGpu();
    gpu.beginPass({.colors = colors, .label = "haylen-texture-read"});

    const math::Rect2D area{0.0F, 0.0F, static_cast<float>(width), static_cast<float>(height)};
    gpu.applyViewport(area);
    gpu.applyScissor(area);
    gpu.applyPipeline(pipeline);

    gpu::Device::Bindings bindings;
    bindings.textures[kImageSlot] = texture.getResource()->getImage();
    bindings.samplers[kSamplerSlot] = device.getSampler({.filter = Texture::Filter::Nearest, .mipmaps = true});
    gpu.applyBindings(bindings);

    const int level = place.mipLevel - texture.getResource()->getLoadedLevel();
    const bool encodes = encoded && gpu::ImageInfo::isSrgb(texture.getFormat());
    const PlaceParams params{.place = {static_cast<float>(level), static_cast<float>(place.layer), static_cast<float>(width), encodes ? 1.0F : 0.0F}};
    gpu.applyUniforms(kPlaceBlock, std::as_bytes(std::span(&params, 1)));

    // Only the images of a swapchain turn, so the positions of a render target stay as they are.
    const TurnParams turn{.turn = {1.0F, 0.0F, 0.0F, 1.0F}};
    gpu.applyUniforms(kTurnBlock, std::as_bytes(std::span(&turn, 1)));
    gpu.draw(0, 3, 1);
    gpu.endPass();
}

// The image holds the texels in linear order as the sampler hands them over, so nothing takes the curve of sRGB back.
void TextureReads::copy(FrameComposer& composer, const Texture& source, gpu::Device::Image image, gpu::Device::PixelFormat format, std::shared_ptr<const void> owner) {
    Device& device = composer.getDevice();
    FrameComposer::ImagePass pass{.image = image, .width = source.getWidth(), .height = source.getHeight(), .pipeline = getCopyPipeline(device, gpu::Device::TextureType::Flat, format), .label = "haylen-texture-copy", .owner = std::move(owner)};
    pass.bindings.textures[kImageSlot] = source.getResource()->getImage();
    pass.bindings.samplers[kSamplerSlot] = device.getSampler({.filter = Texture::Filter::Nearest, .mipmaps = true});

    const PlaceParams params{};
    const TurnParams turn{.turn = {1.0F, 0.0F, 0.0F, 1.0F}};
    const std::array<FrameComposer::ImagePass::Block, 2> blocks{{{.slot = kPlaceBlock, .bytes = std::as_bytes(std::span(&params, 1))}, {.slot = kTurnBlock, .bytes = std::as_bytes(std::span(&turn, 1))}}};
    composer.addImagePass(std::move(pass), blocks, std::span(&source, 1));
}

// The picture is a texture of a render target, so the composer keeps it as the owner of the image until the pass ran.
void TextureReads::show(FrameComposer& composer, const Texture& source, const TextureDisplay& display, const RenderTarget& picture) {
    Device& device = composer.getDevice();
    const std::shared_ptr<TextureResource>& resource = source.getResource();
    const Output output = gpu::ImageInfo::isDepth(source.getFormat()) ? Output::DepthPicture : Output::Picture;
    FrameComposer::ImagePass pass{.image = picture.getColorAttachment(0), .width = picture.getWidth(), .height = picture.getHeight(), .pipeline = getPipeline(device, source.getType(), output), .label = "haylen-texture-picture", .owner = picture.getResource()};
    pass.bindings.textures[kImageSlot] = resource->getImage();
    pass.bindings.samplers[kSamplerSlot] = device.getSampler({.filter = Texture::Filter::Nearest, .mipmaps = true});

    const TextureDisplay::Channels channels = display.channels.value_or(getChannels(source));
    const bool colors = channels == TextureDisplay::Channels::Rgba || channels == TextureDisplay::Channels::Rgb;
    const bool encodes = holdsLight(source.getFormat()) && (colors || gpu::ImageInfo::isSrgb(source.getFormat()));
    const auto width = static_cast<float>(std::max(1, source.getWidth() >> display.place.mipLevel));
    const auto height = static_cast<float>(std::max(1, source.getHeight() >> display.place.mipLevel));
    PictureParams params;
    params.level.place = {static_cast<float>(display.place.mipLevel - resource->getLoadedLevel()), static_cast<float>(display.place.layer), width, encodes ? 1.0F : 0.0F};
    params.view = {width / static_cast<float>(pass.width), height / static_cast<float>(pass.height), display.low, 1.0F / (display.high - display.low)};
    params.picture = {channels == TextureDisplay::Channels::Rgba ? 1.0F : 0.0F, resource->isPremultiplied() ? 1.0F : 0.0F, colors ? 0.0F : 1.0F, 0.0F};
    if (!colors) {
        params.channel[static_cast<std::size_t>(channels) - static_cast<std::size_t>(TextureDisplay::Channels::Red)] = 1.0F;
    }

    const TurnParams turn{.turn = {1.0F, 0.0F, 0.0F, 1.0F}};
    const std::array<FrameComposer::ImagePass::Block, 2> blocks{{{.slot = kPlaceBlock, .bytes = std::as_bytes(std::span(&params, 1))}, {.slot = kTurnBlock, .bytes = std::as_bytes(std::span(&turn, 1))}}};
    composer.addImagePass(std::move(pass), blocks, std::span(&source, 1));
}

// The targets hold 8 bits whatever the texture does, so one pipeline serves each kind of texture for each output.
gpu::Device::Pipeline TextureReads::getPipeline(Device& device, gpu::Device::TextureType type, Output output) {
    constexpr std::uint64_t kOutputs = 4;
    const std::uint64_t key = static_cast<std::uint64_t>(type) * kOutputs + static_cast<std::uint64_t>(output);
    return getPipeline(device, key, getProgramName(type, output), gpu::Device::PixelFormat::Rgba8, output == Output::Floats ? kChannels : 1);
}

// The images of a copy take the channels as floats, whatever their format, so the program that writes the bytes of a pixel fills them.
gpu::Device::Pipeline TextureReads::getCopyPipeline(Device& device, gpu::Device::TextureType type, gpu::Device::PixelFormat format) {
    constexpr std::uint64_t kFormats = core::EnumNames<gpu::Device::PixelFormat>::kNames.size();
    const std::uint64_t key = kCopyKey + (static_cast<std::uint64_t>(type) * kFormats) + static_cast<std::uint64_t>(format);
    return getPipeline(device, key, getProgramName(type, Output::Bytes), format, 1);
}

// The program is made the first time that an app reads or copies such a texture, since most apps read none.
gpu::Device::Pipeline TextureReads::getPipeline(Device& device, std::uint64_t key, std::string_view program, gpu::Device::PixelFormat format, std::size_t colors) {
    if (!shader) {
        shader = Shader::parse(core::EmbeddedFiles::getTexelsShader());
    }

    if (const gpu::Device::Pipeline found = shader->findPipeline(key); found.isValid()) {
        return found;
    }

    std::array<gpu::Device::ColorTarget, kChannels> targets{};
    targets.fill({.format = format});
    const Shader::Program& made = shader->getProgram(device, program);
    GpuObject<gpu::Device::Pipeline> pipeline = device.makePipeline({.program = made.program.get(), .colors = std::span(targets).first(colors), .label = "haylen-texture-read"});
    return shader->keepPipeline(key, std::move(pipeline));
}

} // namespace haylen::graphics
