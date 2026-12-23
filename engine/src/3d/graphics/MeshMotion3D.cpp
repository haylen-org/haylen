#include "3d/graphics/MeshMotion3D.hpp"

#include <algorithm>
#include <array>
#include <cstdint>
#include <cstring>

#include "haylen/graphics/Device.hpp"
#include "haylen/graphics/TextureResource.hpp"

namespace haylen::graphics3d {

// The ranges of the vertices follow the header, and one entry of each vertex follows them.
Mesh3D::Deformation MeshMotion3D::describe() const noexcept {
    return {.rangesTexel = Mesh3D::kDeformationHeader, .entriesTexel = Mesh3D::kDeformationHeader + static_cast<int>(vertexCount), .entryTexels = 1, .keepsMotion = true};
}

int MeshMotion3D::countRows() const noexcept {
    const std::size_t count = static_cast<std::size_t>(Mesh3D::kDeformationHeader) + vertexCount * 2;
    return static_cast<int>((count + Mesh3D::kDeformationWidth - 1) / Mesh3D::kDeformationWidth);
}

std::size_t MeshMotion3D::countMostVertices(int rows) noexcept {
    const std::size_t texels = static_cast<std::size_t>(rows) * Mesh3D::kDeformationWidth;
    return (texels - Mesh3D::kDeformationHeader) / 2;
}

void MeshMotion3D::beginFrame(bool follows) noexcept {
    followed = follows;
    moved = false;
}

graphics::Texture MeshMotion3D::beginWrite(graphics::Device& device) {
    if (!followed) {
        return {};
    }

    if (!texture.isValid()) {
        texture = device.createStorageTexture({.width = Mesh3D::kDeformationWidth, .height = countRows(), .format = gpu::Device::PixelFormat::Rgba32Float}, kImageOptions);
    }

    moved = true;
    return texture;
}

void MeshMotion3D::add(graphics::Device& device, std::size_t firstVertex, std::span<const math::Vec3> places, std::span<const std::byte> before, std::size_t stride) {
    if (!followed || written) {
        return;
    }

    const std::size_t entries = (static_cast<std::size_t>(Mesh3D::kDeformationHeader) + vertexCount) * kTexelFloats;
    if (texels.empty()) {
        makeTexels(device);
    } else if (!moved) {
        std::fill(texels.begin() + static_cast<std::ptrdiff_t>(entries), texels.end(), 0.0F);
    }

    for (std::size_t index = 0; index < places.size(); ++index) {
        math::Vec3 old;
        std::memcpy(&old, before.data() + index * stride, sizeof(old));
        float* entry = texels.data() + entries + (firstVertex + index) * kTexelFloats;
        entry[0] += old.x - places[index].x;
        entry[1] += old.y - places[index].y;
        entry[2] += old.z - places[index].z;
    }

    moved = true;
    const int firstRow = static_cast<int>(entries / kTexelFloats) / Mesh3D::kDeformationWidth;
    device.updateTexture(texture, getPixels(), {0, firstRow, Mesh3D::kDeformationWidth, countRows() - firstRow});
}

// The header names no skin and entries that move positions alone, and the range of each vertex holds the one entry of the vertex.
void MeshMotion3D::makeTexels(graphics::Device& device) {
    const Mesh3D::Deformation deformation = describe();
    texels.assign(static_cast<std::size_t>(countRows()) * Mesh3D::kDeformationWidth * kTexelFloats, 0.0F);
    texels[1] = static_cast<float>(deformation.rangesTexel);
    texels[2] = static_cast<float>(deformation.entriesTexel);
    for (std::size_t vertex = 0; vertex < vertexCount; ++vertex) {
        float* range = texels.data() + (static_cast<std::size_t>(deformation.rangesTexel) + vertex) * kTexelFloats;
        range[0] = static_cast<float>(vertex);
        range[1] = 1.0F;
    }

    const std::array<std::span<const std::byte>, 1> levels{std::as_bytes(std::span(texels))};
    texture = device.createDynamicTexture({.width = Mesh3D::kDeformationWidth, .height = countRows(), .format = gpu::Device::PixelFormat::Rgba32Float, .levels = levels}, kImageOptions);

    // A new device holds an empty image, and the updates write the entries alone.
    device.follow({.refill = [this, &device] { device.updateTexture(texture, getPixels()); }}, lifetime.getLifetime());
}

std::span<const std::uint8_t> MeshMotion3D::getPixels() const noexcept {
    return {reinterpret_cast<const std::uint8_t*>(texels.data()), texels.size() * sizeof(float)};
}

gpu::Device::Image MeshMotion3D::getImage() const noexcept {
    return texture.isValid() ? texture.getResource()->getImage() : gpu::Device::Image{};
}

std::size_t MeshMotion3D::countBytes() const noexcept {
    return texture.isValid() ? static_cast<std::size_t>(countRows()) * Mesh3D::kDeformationWidth * kTexelFloats * sizeof(float) : 0;
}

} // namespace haylen::graphics3d
