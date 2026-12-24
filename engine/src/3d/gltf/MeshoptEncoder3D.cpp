#include "3d/gltf/MeshoptEncoder3D.hpp"

#include <meshoptimizer.h>

#include <algorithm>
#include <cstddef>
#include <cstring>

namespace haylen::gltf {

bool MeshoptEncoder3D::accepts(Mode mode, std::uint64_t count, std::uint32_t stride) noexcept {
    if (count == 0) {
        return false;
    }

    const bool holdsIndices = stride == 2 || stride == 4;
    switch (mode) {
    case Mode::Triangles:
        return holdsIndices && count % 3 == 0;
    case Mode::Indices:
        return holdsIndices;
    case Mode::Attributes:
        break;
    }

    return stride % 4 == 0 && stride <= kMaxStride;
}

std::vector<std::uint8_t> MeshoptEncoder3D::encode(Mode mode, std::span<const std::uint8_t> bytes, std::uint32_t stride) {
    const std::size_t count = bytes.size() / stride;
    if (mode == Mode::Attributes) {
        std::vector<std::uint8_t> encoded(meshopt_encodeVertexBufferBound(count, stride));
        encoded.resize(meshopt_encodeVertexBuffer(encoded.data(), encoded.size(), bytes.data(), count, stride));
        return encoded;
    }

    const std::vector<std::uint32_t> indices = readIndices(bytes, stride);
    const std::size_t vertices = std::ranges::max(indices) + std::size_t{1};
    if (mode == Mode::Indices) {
        std::vector<std::uint8_t> encoded(meshopt_encodeIndexSequenceBound(count, vertices));
        encoded.resize(meshopt_encodeIndexSequence(encoded.data(), encoded.size(), indices.data(), count));
        return encoded;
    }

    std::vector<std::uint8_t> encoded(meshopt_encodeIndexBufferBound(count, vertices));
    encoded.resize(meshopt_encodeIndexBuffer(encoded.data(), encoded.size(), indices.data(), count));
    return encoded;
}

std::vector<std::uint32_t> MeshoptEncoder3D::readIndices(std::span<const std::uint8_t> bytes, std::uint32_t stride) {
    std::vector<std::uint32_t> indices(bytes.size() / stride);
    for (std::size_t index = 0; index < indices.size(); ++index) {
        std::memcpy(&indices[index], bytes.data() + index * stride, stride);
    }

    return indices;
}

} // namespace haylen::gltf
