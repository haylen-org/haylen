#include "3d/graphics/VolumeTables3D.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <utility>

#include "haylen/gpu/Device.hpp"

namespace haylen::graphics3d {

void VolumeTables3D::buildTransfer(std::span<const Volume3D::TransferPoint> points) {
    transfer.build(points);
    transferChanged = true;
}

void VolumeTables3D::buildSpaces(const VolumeData3D& data, const VolumeSpaces3D::Reach& reach) {
    spaces.build(data, transfer, reach);
    counts = data.getBlockCounts();
    spacesChanged = true;
}

void VolumeTables3D::send(graphics::Device& device) {
    if (std::exchange(transferChanged, false)) {
        sendTransfer(device);
    }

    if (std::exchange(spacesChanged, false)) {
        sendSpaces(device);
    }
}

void VolumeTables3D::write(graphics::Device& device) {
    transferChanged = transferChanged || transferTexture.isValid();
    spacesChanged = spacesChanged || spacesTexture.isValid();
    send(device);
}

void VolumeTables3D::sendTransfer(graphics::Device& device) {
    constexpr int kWidth = static_cast<int>(VolumeTransfer3D::kColumns);
    constexpr int kHeight = static_cast<int>(VolumeTransfer3D::kRows);
    const std::span<const std::byte> bytes = std::as_bytes(transfer.getTexels());
    if (transferTexture.isValid()) {
        device.updateTexture(transferTexture, std::span(reinterpret_cast<const std::uint8_t*>(bytes.data()), bytes.size()));
        return;
    }

    const std::array<std::span<const std::byte>, 1> levels{bytes};
    transferTexture = device.createDynamicTexture({.width = kWidth, .height = kHeight, .format = gpu::Device::PixelFormat::Rgba32Float, .levels = levels}, {.filter = graphics::Texture::Filter::Nearest, .mipmaps = false, .colorSpace = graphics::Texture::ColorSpace::Linear, .announcesLoss = false});
}

void VolumeTables3D::sendSpaces(graphics::Device& device) {
    const std::span<const std::uint8_t> distances = spaces.getDistances();
    if (!spacesTexture.isValid() || sentCounts != counts) {
        const std::array<std::span<const std::byte>, 1> levels{std::as_bytes(distances)};
        spacesTexture = device.createDynamicTexture({.type = gpu::Device::TextureType::Volume, .width = counts.width, .height = counts.height, .depth = counts.depth, .format = gpu::Device::PixelFormat::R8, .levels = levels}, {.filter = graphics::Texture::Filter::Nearest, .mipmaps = false, .colorSpace = graphics::Texture::ColorSpace::Linear, .announcesLoss = false});
        sentCounts = counts;
        return;
    }

    const std::size_t slice = distances.size() / static_cast<std::size_t>(counts.depth);
    for (int layer = 0; layer < counts.depth; ++layer) {
        device.updateTexture(spacesTexture, layer, distances.subspan(slice * static_cast<std::size_t>(layer), slice), {.x = 0, .y = 0, .width = counts.width, .height = counts.height});
    }
}

} // namespace haylen::graphics3d
