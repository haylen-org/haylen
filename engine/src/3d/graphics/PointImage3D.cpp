#include "3d/graphics/PointImage3D.hpp"

#include <algorithm>
#include <format>
#include <stdexcept>
#include <utility>

#include "haylen/math/Color.hpp"

namespace haylen::graphics3d {

PointImage3D::PointImage3D(graphics::Device& device, int columns, int rows) : width(columns), height(rows), pixels(static_cast<std::size_t>(columns) * static_cast<std::size_t>(rows) * kTexelBytes) {
    if (const int most = device.getMaxTextureSize(); std::max(width, height) > most) {
        throw std::runtime_error(std::format("A point cloud needs a texture of {} by {} pixels, but this device holds at most {} along each side. Draw a cloud with fewer points.", width, height, most));
    }

    texture = device.createDynamicTexture(width, height, math::Color::transparent(), {.filter = graphics::Texture::Filter::Nearest, .mipmaps = false, .colorSpace = graphics::Texture::ColorSpace::Linear, .announcesLoss = false});
}

std::size_t PointImage3D::getPlace(int x, int y) const noexcept {
    return (static_cast<std::size_t>(y) * static_cast<std::size_t>(width) + static_cast<std::size_t>(x)) * kTexelBytes;
}

void PointImage3D::put(int x, int y, std::span<const std::uint8_t> texels) {
    std::ranges::copy(texels, pixels.begin() + static_cast<std::ptrdiff_t>(getPlace(x, y)));
    const graphics::Device::Region written{.x = x, .y = y, .width = static_cast<int>(texels.size() / kTexelBytes), .height = 1};
    changed = changed ? changed->merged(written) : written;
}

PointImage3D::Texel PointImage3D::read(int x, int y) const noexcept {
    Texel texel{};
    std::ranges::copy(std::span(pixels).subspan(getPlace(x, y), kTexelBytes), texel.begin());
    return texel;
}

void PointImage3D::send(graphics::Device& device) {
    if (changed) {
        device.updateTexture(texture, pixels, *std::exchange(changed, std::nullopt));
    }
}

void PointImage3D::write(graphics::Device& device) {
    changed = graphics::Device::Region{.x = 0, .y = 0, .width = width, .height = height};
    send(device);
}

} // namespace haylen::graphics3d
