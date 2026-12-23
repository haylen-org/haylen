#include "graphics/DeviceState.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <format>
#include <memory>
#include <stdexcept>
#include <string_view>
#include <utility>

#include "gpu/ImageInfo.hpp"
#include "graphics/RenderTargetResource.hpp"
#include "haylen/graphics/TextureResource.hpp"

namespace haylen::graphics {

// Mipmaps an image brings from its decoding are taken as they are, and the others are made here.
gpu::Device::Image DeviceState::createTextureImage(const Image& image, bool mipmaps, std::size_t& bytes, int& mipLevels) {
    bytes = getImageBytes(image.getWidth(), image.getHeight(), gpu::Device::PixelFormat::Rgba8);
    Image levels;
    std::span<const Image> made;
    if (mipmaps) {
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
    return gpu->makeImage({.width = image.getWidth(), .height = image.getHeight(), .mipLevels = mipLevels, .format = gpu::Device::PixelFormat::Rgba8, .kind = gpu::Device::ImageKind::Texture, .levels = pixels, .label = "haylen-texture"});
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

gpu::Device::Image DeviceState::createStagedImage(const Device::TextureData& data, bool mipmaps, int& mipLevels) {
    const gpu::Device::ImageDesc shape{.type = data.type, .width = data.width, .height = data.height, .layers = getLayers(data), .format = data.format};
    mipLevels = mipmaps ? gpu::ImageInfo::getMaxMipLevels(shape) : 1;
    return gpu->makeImage({.type = data.type, .width = data.width, .height = data.height, .layers = shape.layers, .mipLevels = mipLevels, .format = data.format, .kind = gpu::Device::ImageKind::Dynamic, .label = "haylen-dynamic-texture"});
}

// The pixels of each layer of the first level reach the image with the next upload, the way the changes of a dynamic texture do.
Texture DeviceState::createStagedTexture(const Device::TextureData& data, Texture::Options options, bool dynamic) {
    settleColorSpace(options, data.format);
    const bool mipmaps = options.mipmaps.value_or(false);
    options.mipmaps = mipmaps;
    options = samplers.settle(options);
    const int layers = getLayers(data);
    auto resource = std::make_shared<TextureResource>();
    resource->image = own(createStagedImage(data, mipmaps, resource->mipLevels));
    const gpu::Device::ImageDesc shape{.type = data.type, .width = data.width, .height = data.height, .layers = layers, .format = data.format};
    std::size_t bytes = 0;
    for (int level = 0; level < resource->mipLevels; ++level) {
        bytes += gpu::ImageInfo::getLevelBytes(shape, level);
    }

    resource->tracked.setBytes(bytes);
    resource->sampler = samplers.get(options);
    resource->width = data.width;
    resource->height = data.height;
    addTexture(resource);
    resource->options = options;
    setFormat(*resource, data.format);
    resource->type = data.type;
    resource->layers = layers;
    resource->dynamic = dynamic;
    resource->generatesMipmaps = mipmaps;
    resource->staged.resize(static_cast<std::size_t>(layers));

    const std::size_t layerBytes = getImageBytes(data.width, data.height, data.format);
    const auto* first = reinterpret_cast<const std::uint8_t*>(data.levels.front().data());
    for (int layer = 0; layer < layers; ++layer) {
        const std::span<const std::uint8_t> pixels(first + (static_cast<std::size_t>(layer) * layerBytes), layerBytes);
        uploads.stage(resource, layer, pixels, {0, 0, data.width, data.height});
    }

    return Texture(std::move(resource));
}

std::size_t DeviceState::getImageBytes(int width, int height, gpu::Device::PixelFormat format) {
    return gpu::ImageInfo::getRegionBytes(format, width, height);
}

// Each color takes a texture of one sample and, when the target has several, the samples that resolve into it, and a depth takes the texture that draws sample when the target keeps it, with the samples that resolve into it, or else an attachment alone. The first texture counts the bytes of the attachments that no texture holds, which take no memory where the device keeps the transient images of a memoryless target in its tiles.
RenderTarget DeviceState::createRenderTarget(int width, int height, Texture::Options options, const RenderTarget::Options& attachments) {
    options.mipmaps = options.mipmaps.value_or(false);
    options = samplers.settle(options);
    auto resource = std::make_shared<RenderTargetResource>();
    resource->options = attachments;
    const bool multisampled = attachments.samples > 1;
    std::size_t attachmentBytes = 0;
    for (const gpu::Device::PixelFormat format : attachments.colors) {
        resource->textures.push_back(createTargetTexture({.width = width, .height = height, .format = format, .kind = gpu::Device::ImageKind::RenderTarget, .label = "haylen-render-target"}, options));
        if (multisampled) {
            resource->samples.push_back(own(gpu->makeImage({.width = width, .height = height, .sampleCount = attachments.samples, .format = format, .kind = gpu::Device::ImageKind::RenderTarget, .transient = attachments.memoryless, .label = "haylen-render-target-samples"})));
            attachmentBytes += getImageBytes(width, height, format) * static_cast<std::size_t>(attachments.samples);
        }
    }

    if (attachments.depthFormat) {
        const gpu::Device::PixelFormat format = *attachments.depthFormat;
        if (attachments.depthTexture) {
            Texture::Options sampling = options;
            sampling.filter = Texture::Filter::Nearest;
            sampling.mipmaps = false;
            sampling.anisotropy = 1;
            resource->depthTexture = createTargetTexture({.width = width, .height = height, .format = format, .kind = gpu::Device::ImageKind::DepthStencil, .label = "haylen-render-target"}, samplers.settle(sampling));
        }

        if (multisampled || !attachments.depthTexture) {
            resource->depth = own(gpu->makeImage({.width = width, .height = height, .sampleCount = attachments.samples, .format = format, .kind = gpu::Device::ImageKind::DepthStencil, .transient = attachments.memoryless, .label = "haylen-render-target-depth"}));
            attachmentBytes += getImageBytes(width, height, format) * static_cast<std::size_t>(attachments.samples);
        }
    }

    if (attachments.memoryless && gpu->getCapabilities().memorylessAttachments) {
        attachmentBytes = 0;
    }

    TextureResource& first = *resource->textures.front().getResource();
    first.tracked.setBytes(first.getBytes() + attachmentBytes);
    return RenderTarget(std::move(resource));
}

// The images of an owner outside the engine take no memory of the engine, and the depth is an attachment without a texture.
RenderTarget DeviceState::importRenderTarget(const RenderTarget::External& images) {
    auto resource = std::make_shared<RenderTargetResource>();
    resource->options.colors = {images.color.format};
    if (images.depth) {
        resource->options.depthFormat = images.depth->format;
        resource->depth = own(gpu->importImage(*images.depth));
    }

    const Texture::Options options = samplers.settle({});
    auto texture = std::make_shared<TextureResource>(TextureResource::targets);
    texture->image = own(gpu->importImage(images.color));
    texture->sampler = samplers.get(options);
    texture->width = images.color.width;
    texture->height = images.color.height;
    addTexture(texture);
    texture->options = options;
    setFormat(*texture, images.color.format);
    texture->target = true;
    resource->textures.push_back(Texture(std::move(texture)));
    return RenderTarget(std::move(resource));
}

// The list lets go of the textures that went only once it doubled, so a new texture costs the same however many live.
void DeviceState::addTexture(const std::shared_ptr<TextureResource>& resource) {
    resource->id = nextTextureId++;
    if (textures.size() >= textureRoom) {
        std::erase_if(textures, [](const std::weak_ptr<TextureResource>& entry) { return entry.expired(); });
        textureRoom = std::max(kTextureRoom, textures.size() * 2);
    }

    textures.push_back(resource);
}

Texture DeviceState::createTargetTexture(gpu::Device::ImageDesc shape, Texture::Options options) {
    settleColorSpace(options, shape.format);
    auto texture = std::make_shared<TextureResource>(TextureResource::targets);
    const bool mipmaps = options.mipmaps.value_or(false);
    const int levels = mipmaps ? gpu::ImageInfo::getMaxMipLevels(shape) : 1;
    shape.mipLevels = levels;
    texture->image = own(gpu->makeImage(shape));
    std::size_t bytes = 0;
    for (int level = 0; level < levels; ++level) {
        bytes += gpu::ImageInfo::getLevelBytes(shape, level);
    }

    texture->tracked.setBytes(bytes);
    texture->mipLevels = levels;
    texture->generatesMipmaps = mipmaps;
    texture->sampler = samplers.get(options);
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
