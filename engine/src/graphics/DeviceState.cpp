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
    resource->id = nextTextureId++;
    resource->options = options;
    resource->format = data.format;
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
    options.mipmaps = false;
    options = samplers.settle(options);
    auto resource = std::make_shared<RenderTargetResource>();
    resource->options = attachments;
    const bool multisampled = attachments.samples > 1;
    std::size_t attachmentBytes = 0;
    for (const gpu::Device::PixelFormat format : attachments.colors) {
        resource->textures.push_back(createTargetTexture(width, height, format, gpu::Device::ImageKind::RenderTarget, options));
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
            sampling.anisotropy = 1;
            resource->depthTexture = createTargetTexture(width, height, format, gpu::Device::ImageKind::DepthStencil, samplers.settle(sampling));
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
    first.tracked.setBytes(getImageBytes(width, height, first.format) + attachmentBytes);
    return RenderTarget(std::move(resource));
}

Texture DeviceState::createTargetTexture(int width, int height, gpu::Device::PixelFormat format, gpu::Device::ImageKind kind, Texture::Options options) {
    auto texture = std::make_shared<TextureResource>(TextureResource::targets);
    texture->image = own(gpu->makeImage({.width = width, .height = height, .format = format, .kind = kind, .label = "haylen-render-target"}));
    texture->tracked.setBytes(getImageBytes(width, height, format));
    texture->sampler = samplers.get(options);
    texture->width = width;
    texture->height = height;
    texture->id = nextTextureId++;
    texture->options = options;
    texture->format = format;
    texture->flipped = !gpu->getCapabilities().originTopLeft;
    return Texture(std::move(texture));
}

} // namespace haylen::graphics
