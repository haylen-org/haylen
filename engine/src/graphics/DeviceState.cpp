#include "graphics/DeviceState.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <format>
#include <limits>
#include <memory>
#include <stdexcept>
#include <string_view>
#include <utility>

#include "gpu/ImageInfo.hpp"
#include "graphics/BufferResource.hpp"
#include "graphics/RenderTargetResource.hpp"
#include "graphics/ShaderResource.hpp"
#include "haylen/graphics/ContentCopy.hpp"
#include "haylen/graphics/TextureResource.hpp"

namespace haylen::graphics {

void DeviceState::boundPipelines() {
    std::array<std::size_t, std::numeric_limits<std::uint8_t>::max() + 1> waiting{};
    std::size_t kept = 0;
    // clang-format off
    shaders.forEach([&](ShaderResource& shader) {
        shader.agePipelines();
        for (const auto& [key, pipeline] : shader.pipelines) {
            ++waiting[pipeline.idleRounds];
            ++kept;
        }
    });
    // clang-format on
    if (kept <= pipelineLimit) {
        return;
    }

    std::size_t rounds = waiting.size();
    while (kept > pipelineLimit && rounds > ShaderResource::kIdleRounds) {
        kept -= waiting[--rounds];
    }

    if (rounds < waiting.size()) {
        shaders.forEach([rounds](ShaderResource& shader) { shader.releaseIdlePipelines(static_cast<std::uint8_t>(rounds)); });
    }
}

// Mipmaps an image brings from its decoding are taken as they are, and the others are made here.
GpuObject<gpu::Device::Image> DeviceState::createTextureImage(const Image& image, const Texture::Options& options, std::size_t& bytes, int& mipLevels) {
    bytes = getImageBytes(image.getWidth(), image.getHeight(), gpu::Device::PixelFormat::Rgba8);
    Image levels;
    std::span<const Image> made;
    if (options.hasMipmaps()) {
        made = image.getMipmaps();
        if (made.empty() && (image.getWidth() > 1 || image.getHeight() > 1)) {
            levels = image;
            levels.buildMipmaps();
            made = levels.getMipmaps();
        }
    }

    std::vector<std::span<const std::byte>> pixels;
    pixels.reserve(made.size() + 1);
    pixels.push_back(std::as_bytes(image.getPixels()));
    for (const Image& level : made) {
        pixels.push_back(std::as_bytes(level.getPixels()));
        bytes += level.getPixels().size();
    }

    mipLevels = static_cast<int>(pixels.size());
    return makeImage({.width = image.getWidth(), .height = image.getHeight(), .mipLevels = mipLevels, .format = gpu::Device::PixelFormat::Rgba8, .kind = gpu::Device::ImageKind::Texture, .levels = pixels, .label = "haylen-texture"}, options.keepContent);
}

// The bytes of `Rgba8` and `Bgra8` are the pixels of images, which hold colors of sRGB, while the other formats without the curve of sRGB hold values as they are.
void DeviceState::settleColorSpace(Texture::Options& options, gpu::Device::PixelFormat format) {
    if (options.colorSpace == Texture::ColorSpace::DisplayP3) {
        throw std::invalid_argument("Only a texture made from an image takes the color space \"displayP3\", which the engine brings to sRGB as it uploads the image, so a dynamic texture, a render target or texture data takes \"srgb\" or \"linear\".");
    }

    if (gpu::ImageInfo::isSrgb(format)) {
        if (options.colorSpace == Texture::ColorSpace::Linear) {
            const std::string_view name = core::EnumNames<gpu::Device::PixelFormat>::name(format);
            throw std::invalid_argument(std::format("A texture in the format \"{}\" holds colors of sRGB that the GPU decodes as it samples them, so it takes the color space \"srgb\", not \"linear\".", name));
        }

        options.colorSpace = Texture::ColorSpace::Srgb;
        return;
    }

    const bool image = format == gpu::Device::PixelFormat::Rgba8 || format == gpu::Device::PixelFormat::Bgra8;
    options.colorSpace = options.colorSpace.value_or(image ? Texture::ColorSpace::Srgb : Texture::ColorSpace::Linear);
}

void DeviceState::setFormat(TextureResource& resource, gpu::Device::PixelFormat format) const {
    resource.format = format;
    resource.filterable = gpu->getCapabilities().getFormat(format).filter;
}

int DeviceState::getLayers(const Device::TextureData& data) noexcept {
    return data.type == gpu::Device::TextureType::Volume ? data.depth : data.layers;
}

GpuObject<gpu::Device::Image> DeviceState::createStagedImage(const Device::TextureData& data, bool mipmaps, int& mipLevels) {
    const gpu::Device::ImageDesc shape{.type = data.type, .width = data.width, .height = data.height, .layers = getLayers(data), .format = data.format};
    mipLevels = mipmaps ? gpu::ImageInfo::getMaxMipLevels(shape) : 1;
    return makeImage({.type = data.type, .width = data.width, .height = data.height, .layers = shape.layers, .mipLevels = mipLevels, .format = data.format, .kind = gpu::Device::ImageKind::Dynamic, .label = "haylen-dynamic-texture"});
}

// The pixels of each layer of the first level reach the image with the next upload, the way the changes of a dynamic texture do.
Texture DeviceState::createStagedTexture(const Device::TextureData& data, Texture::Options options, bool dynamic) {
    settleColorSpace(options, data.format);
    const bool mipmaps = options.mipmaps.value_or(false);
    options.mipmaps = mipmaps;
    samplers.check(options);
    const int layers = getLayers(data);
    auto resource = std::make_shared<TextureResource>();
    resource->image = createStagedImage(data, mipmaps, resource->mipLevels);
    const gpu::Device::ImageDesc shape{.type = data.type, .width = data.width, .height = data.height, .layers = layers, .format = data.format};
    std::size_t bytes = 0;
    for (int level = 0; level < resource->mipLevels; ++level) {
        bytes += gpu::ImageInfo::getLevelBytes(shape, level);
    }

    resource->tracked.setBytes(bytes);
    resource->sampler = samplers.share(options);
    resource->width = data.width;
    resource->height = data.height;
    addTexture(resource);
    resource->options = options;
    setFormat(*resource, data.format);
    resource->type = data.type;
    resource->layers = layers;
    resource->dynamic = dynamic;
    resource->generatesMipmaps = resource->mipLevels > 1;
    resource->staged.resize(static_cast<std::size_t>(layers));

    if (!dynamic && options.keepContent) {
        resource->content = std::make_shared<const ContentCopy>(data.levels.first(1), jobs);
    }

    const std::size_t layerBytes = getImageBytes(data.width, data.height, data.format);
    const auto* first = reinterpret_cast<const std::uint8_t*>(data.levels.front().data());
    for (int layer = 0; layer < layers; ++layer) {
        const std::span<const std::uint8_t> pixels(first + (static_cast<std::size_t>(layer) * layerBytes), layerBytes);
        uploads.stage(resource, layer, pixels, {0, 0, data.width, data.height});
    }

    return Texture(std::move(resource));
}

Texture DeviceState::createBlockTexture(const gpu::Device::ImageDesc& shape, Texture::Options options) {
    settleColorSpace(options, shape.format);
    samplers.check(options);
    auto resource = std::make_shared<TextureResource>();
    resource->image = makeImage(shape);
    std::size_t bytes = 0;
    for (int level = 0; level < shape.mipLevels; ++level) {
        bytes += gpu::ImageInfo::getLevelBytes(shape, level);
    }

    resource->tracked.setBytes(bytes);
    resource->sampler = samplers.share(options);
    resource->width = shape.width;
    resource->height = shape.height;
    addTexture(resource);
    resource->options = options;
    setFormat(*resource, shape.format);
    resource->type = shape.type;
    resource->layers = shape.layers;
    resource->mipLevels = shape.mipLevels;
    resource->blocks = true;
    return Texture(std::move(resource));
}

// A texture that an image replaced since brings its pixels with that image, one that shows the frames of a stream waits for the next frame, a view shows what its texture holds, and the state of a simulation starts at zero again.
void DeviceState::restoreTextures() {
    unwritten.clear();
    for (const std::shared_ptr<TextureResource>& resource : textures.getObjects()) {
        if (resource->viewed != nullptr) {
            continue;
        }

        const bool waiting = uploads.isWaitingWhole(*resource);
        const bool drawn = resource->target || resource->storage || resource->simulated || resource->blocks;
        resource->emptied = !waiting && (resource->dynamic || drawn || !resource->options.keepContent);
        if (resource->emptied && (drawn || resource->frame)) {
            unwritten.emplace(resource->getImage().id, resource);
        }

        if (resource->frame || waiting || (!resource->dynamic && resource->content == nullptr)) {
            continue;
        }

        std::vector<std::byte> bytes = resource->content != nullptr ? resource->content->read() : std::vector<std::byte>(getImageBytes(resource->width, resource->height, resource->format) * resource->staged.size());
        uploads.restage(resource, std::span(reinterpret_cast<std::uint8_t*>(bytes.data()), bytes.size()));
    }
}

// The clear of a simulation leaves its image as empty as it came back.
void DeviceState::noteWritten(gpu::Device::Image image) {
    objects.noteWrite(image);
    const auto found = unwritten.find(image.id);
    if (found == unwritten.end() || imageClears.owes(image)) {
        return;
    }

    if (const std::shared_ptr<TextureResource> texture = found->second.lock()) {
        texture->emptied = false;
    }

    unwritten.erase(found);
}

GpuObject<gpu::Device::Image> DeviceState::makeImage(const gpu::Device::ImageDesc& desc, bool keepContent) {
    GpuObject<gpu::Device::Image> made = own(gpu->makeImage(desc));
    objects.keep(made.get(), desc, keepContent);
    return made;
}

GpuObject<gpu::Device::Image> DeviceState::makeView(const gpu::Device::ViewDesc& desc) {
    return keep(gpu->makeView(desc), desc);
}

GpuObject<gpu::Device::Buffer> DeviceState::makeBuffer(const gpu::Device::BufferDesc& desc, bool keepContent) {
    GpuObject<gpu::Device::Buffer> made = own(gpu->makeBuffer(desc));
    objects.keep(made.get(), desc, keepContent);
    return made;
}

std::size_t DeviceState::getImageBytes(int width, int height, gpu::Device::PixelFormat format) {
    return gpu::ImageInfo::getRegionBytes(format, width, height);
}

// Each color takes a texture of one sample and, when the target has several, the samples that resolve into it, and a depth takes the texture that draws sample when the target keeps it, with the samples that resolve into it, or else an attachment alone. The first texture counts the bytes of the attachments that no texture holds, which take no memory where the device keeps the transient images of a memoryless target in its tiles.
RenderTarget DeviceState::createRenderTarget(int width, int height, Texture::Options options, const RenderTarget::Options& attachments) {
    options.mipmaps = options.mipmaps.value_or(false);
    options.announcesLoss = attachments.announcesLoss;
    samplers.check(options);
    auto resource = std::make_shared<RenderTargetResource>();
    resource->options = attachments;
    const bool multisampled = attachments.sampleCount > 1;
    std::size_t attachmentBytes = 0;
    for (const gpu::Device::PixelFormat format : attachments.colorFormats) {
        resource->textures.push_back(createTargetTexture({.width = width, .height = height, .format = format, .kind = gpu::Device::ImageKind::RenderTarget, .label = "haylen-render-target"}, options));
        if (multisampled) {
            resource->samples.push_back(makeImage({.width = width, .height = height, .sampleCount = attachments.sampleCount, .format = format, .kind = gpu::Device::ImageKind::RenderTarget, .transient = attachments.memoryless, .label = "haylen-render-target-samples"}));
            attachmentBytes += getImageBytes(width, height, format) * static_cast<std::size_t>(attachments.sampleCount);
        }
    }

    if (attachments.depthFormat) {
        const gpu::Device::PixelFormat format = *attachments.depthFormat;
        if (attachments.depthTexture) {
            Texture::Options sampling = options;
            sampling.filter = Texture::Filter::Nearest;
            sampling.mipmaps = false;
            sampling.anisotropy = 1;
            samplers.check(sampling);
            resource->depthTexture = createTargetTexture({.width = width, .height = height, .format = format, .kind = gpu::Device::ImageKind::DepthStencil, .label = "haylen-render-target"}, sampling);
        }

        if (multisampled || !attachments.depthTexture) {
            resource->depth = makeImage({.width = width, .height = height, .sampleCount = attachments.sampleCount, .format = format, .kind = gpu::Device::ImageKind::DepthStencil, .transient = attachments.memoryless, .label = "haylen-render-target-depth"});
            attachmentBytes += getImageBytes(width, height, format) * static_cast<std::size_t>(attachments.sampleCount);
        }
    }

    if (attachments.memoryless && gpu->getCapabilities().memorylessAttachments) {
        attachmentBytes = 0;
    }

    TextureResource& first = *resource->textures.front().getResource();
    first.tracked.setBytes(first.getBytes() + attachmentBytes);
    renderTargets.add(resource);
    return RenderTarget(std::move(resource));
}

// The images of an owner outside the engine take no memory of the engine and come back only as their owner hands them over again, and the depth is an attachment without a texture.
RenderTarget DeviceState::importRenderTarget(const RenderTarget::External& images) {
    auto resource = std::make_shared<RenderTargetResource>();
    resource->imported = true;
    resource->options.colorFormats = {images.color.format};
    resource->options.announcesLoss = false;
    if (images.depth) {
        resource->options.depthFormat = images.depth->format;
        resource->depth = own(gpu->importImage(*images.depth));
    }

    const Texture::Options options{.filter = Texture::Filter::Nearest, .announcesLoss = false};
    auto texture = std::make_shared<TextureResource>(TextureResource::targets);
    texture->image = own(gpu->importImage(images.color));
    texture->sampler = samplers.share(options);
    texture->width = images.color.width;
    texture->height = images.color.height;
    addTexture(texture);
    texture->options = options;
    setFormat(*texture, images.color.format);
    texture->target = true;
    resource->textures.push_back(Texture(std::move(texture)));
    return RenderTarget(std::move(resource));
}

void DeviceState::addTexture(const std::shared_ptr<TextureResource>& resource) {
    resource->id = nextTextureId++;
    textures.add(resource);
}

Texture DeviceState::createTargetTexture(gpu::Device::ImageDesc shape, Texture::Options options) {
    settleColorSpace(options, shape.format);
    auto texture = std::make_shared<TextureResource>(TextureResource::targets);
    const bool mipmaps = options.mipmaps.value_or(false);
    const int levels = mipmaps ? gpu::ImageInfo::getMaxMipLevels(shape) : 1;
    shape.mipLevels = levels;
    texture->image = makeImage(shape);
    std::size_t bytes = 0;
    for (int level = 0; level < levels; ++level) {
        bytes += gpu::ImageInfo::getLevelBytes(shape, level);
    }

    texture->tracked.setBytes(bytes);
    texture->mipLevels = levels;
    texture->generatesMipmaps = levels > 1;
    texture->sampler = samplers.share(options);
    texture->width = shape.width;
    texture->height = shape.height;
    addTexture(texture);
    texture->options = options;
    setFormat(*texture, shape.format);
    texture->type = shape.type;
    texture->layers = shape.layers;
    texture->target = true;
    return Texture(std::move(texture));
}

} // namespace haylen::graphics
