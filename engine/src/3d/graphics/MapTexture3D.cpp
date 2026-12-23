#include "haylen/3d/graphics/MapTexture3D.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <stdexcept>

namespace haylen::graphics3d {

MapTexture3D::Layers MapTexture3D::pack(std::span<const graphics::Image* const> images) {
    if (images.empty()) {
        throw std::invalid_argument("A map texture needs at least one image, one for each map of its material.");
    }

    Layers layers{.count = static_cast<int>(images.size())};
    for (const graphics::Image* image : images) {
        if (image->isEmpty()) {
            throw std::invalid_argument("An image of a map texture is empty. Give each layer an image of at least one pixel.");
        }

        layers.width = std::max(layers.width, image->getWidth());
        layers.height = std::max(layers.height, image->getHeight());
    }

    const std::size_t layerBytes = static_cast<std::size_t>(layers.width) * static_cast<std::size_t>(layers.height) * 4;
    layers.pixels.resize(layerBytes * images.size());
    for (std::size_t index = 0; index < images.size(); ++index) {
        resample(*images[index], layers.width, layers.height, std::span(layers.pixels).subspan(index * layerBytes, layerBytes));
    }

    return layers;
}

graphics::Texture MapTexture3D::create(graphics::Device& device, std::span<const graphics::Image* const> images) {
    return create(device, pack(images));
}

graphics::Texture MapTexture3D::create(graphics::Device& device, const Layers& layers) {
    const std::span<const std::byte> bytes = std::as_bytes(std::span(layers.pixels));
    const std::span<const std::byte> level = bytes;
    const graphics::Device::TextureData data{.type = gpu::Device::TextureType::Array, .width = layers.width, .height = layers.height, .layers = layers.count, .format = gpu::Device::PixelFormat::Rgba8, .levels = std::span(&level, 1)};
    graphics::Texture::Options options{.filter = graphics::Texture::Filter::Linear, .mipmaps = true, .anisotropy = layers.anisotropy, .colorSpace = graphics::Texture::ColorSpace::Linear};
    options.setWrap(graphics::Texture::Wrap::Repeat);
    return device.createTexture(data, options);
}

// The pixel centers of the layer fall between the pixel centers of the image, whose four nearest pixels blend by their distance, and an image of the size of the layer copies as it is.
void MapTexture3D::resample(const graphics::Image& image, int width, int height, std::span<std::uint8_t> target) {
    const std::span<const std::uint8_t> source = image.getPixels();
    const int sourceWidth = image.getWidth();
    const int sourceHeight = image.getHeight();
    if (sourceWidth == width && sourceHeight == height) {
        std::ranges::copy(source, target.begin());
        return;
    }

    const float stepX = static_cast<float>(sourceWidth) / static_cast<float>(width);
    const float stepY = static_cast<float>(sourceHeight) / static_cast<float>(height);
    for (int y = 0; y < height; ++y) {
        const float placeY = std::clamp((static_cast<float>(y) + 0.5F) * stepY - 0.5F, 0.0F, static_cast<float>(sourceHeight - 1));
        const int top = static_cast<int>(placeY);
        const int bottom = std::min(top + 1, sourceHeight - 1);
        const float down = placeY - static_cast<float>(top);
        for (int x = 0; x < width; ++x) {
            const float placeX = std::clamp((static_cast<float>(x) + 0.5F) * stepX - 0.5F, 0.0F, static_cast<float>(sourceWidth - 1));
            const int left = static_cast<int>(placeX);
            const int right = std::min(left + 1, sourceWidth - 1);
            const float across = placeX - static_cast<float>(left);
            for (int channel = 0; channel < 4; ++channel) {
                const float upperLeft = getChannel(source, sourceWidth, left, top, channel);
                const float lowerLeft = getChannel(source, sourceWidth, left, bottom, channel);
                const float upper = upperLeft + (getChannel(source, sourceWidth, right, top, channel) - upperLeft) * across;
                const float lower = lowerLeft + (getChannel(source, sourceWidth, right, bottom, channel) - lowerLeft) * across;
                const float value = upper + (lower - upper) * down;
                target[getOffset(width, x, y, channel)] = static_cast<std::uint8_t>(std::lround(value));
            }
        }
    }
}

float MapTexture3D::getChannel(std::span<const std::uint8_t> pixels, int width, int column, int row, int channel) noexcept {
    return static_cast<float>(pixels[getOffset(width, column, row, channel)]);
}

std::size_t MapTexture3D::getOffset(int width, int column, int row, int channel) noexcept {
    return (static_cast<std::size_t>(row) * static_cast<std::size_t>(width) + static_cast<std::size_t>(column)) * 4 + static_cast<std::size_t>(channel);
}

} // namespace haylen::graphics3d
