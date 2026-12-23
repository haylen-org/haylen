#include "3d/graphics/VertexLayout3D.hpp"

#include <algorithm>

namespace haylen::graphics3d {

void VertexLayout3D::add(MeshData3D::Semantic semantic, Mesh3D::Layout layout) {
    const std::size_t buffer = layout == Mesh3D::Layout::SeparatePositions && semantic != MeshData3D::Semantic::Position ? 1 : 0;
    if (strides.size() <= buffer) {
        strides.resize(buffer + 1, 0);
    }

    int& stride = strides[buffer];
    attributes.push_back({.semantic = semantic, .buffer = static_cast<int>(buffer), .offset = stride, .format = getFormat(semantic)});
    stride += static_cast<int>(getGpuSize(semantic));
}

bool VertexLayout3D::has(MeshData3D::Semantic semantic) const noexcept {
    return std::ranges::any_of(attributes, [semantic](const Mesh3D::Attribute& attribute) { return attribute.semantic == semantic; });
}

std::size_t VertexLayout3D::getGpuSize(MeshData3D::Semantic semantic) noexcept {
    return semantic == MeshData3D::Semantic::Color ? 4 * sizeof(float) : MeshData3D::getValueSize(semantic);
}

gpu::Device::VertexFormat VertexLayout3D::getFormat(MeshData3D::Semantic semantic) noexcept {
    switch (getGpuSize(semantic) / sizeof(float)) {
    case 2:
        return gpu::Device::VertexFormat::Float2;
    case 3:
        return gpu::Device::VertexFormat::Float3;
    default:
        break;
    }

    return gpu::Device::VertexFormat::Float4;
}

} // namespace haylen::graphics3d
