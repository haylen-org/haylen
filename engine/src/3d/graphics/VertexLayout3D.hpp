#pragma once

#include <cstddef>
#include <vector>

#include "haylen/3d/graphics/Mesh3D.hpp"
#include "haylen/3d/graphics/MeshData3D.hpp"
#include "haylen/gpu/Device.hpp"

namespace haylen::graphics3d {

// Where each attribute of a mesh lies in its vertex buffers and the bytes from one vertex to the next in each, which a mesh and a pool of meshes lay out the same way.
struct VertexLayout3D {
    std::vector<Mesh3D::Attribute> attributes{};
    std::vector<int> strides{};

    // Gives an attribute the next place of its buffer, so the attributes of one buffer lie in the order they are added in, which is the order of `Mesh3D::kAttributes`.
    void add(MeshData3D::Semantic semantic, Mesh3D::Layout layout);

    [[nodiscard]] bool has(MeshData3D::Semantic semantic) const noexcept;

    // The bytes of the attribute on the GPU, where a color takes four floats.
    [[nodiscard]] static std::size_t getGpuSize(MeshData3D::Semantic semantic) noexcept;
    [[nodiscard]] static gpu::Device::VertexFormat getFormat(MeshData3D::Semantic semantic) noexcept;
};

} // namespace haylen::graphics3d
