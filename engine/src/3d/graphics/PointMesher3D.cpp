#include "3d/graphics/PointMesher3D.hpp"

#include <array>

#include "haylen/math/Color.hpp"

namespace haylen::graphics3d {

void PointMesher3D::writeVertices(const PointData3D& data, std::size_t capacity, MeshData3D& mesh) {
    const std::size_t vertices = capacity * kPointVertices;
    mesh.positions.resize(vertices);
    mesh.normals.clear();
    mesh.tangents.clear();
    mesh.uv0.resize(vertices);
    mesh.uv1.resize(vertices);
    mesh.colors.resize(vertices);
    for (std::size_t point = 0; point < data.points.size(); ++point) {
        const math::Color color = data.colors.empty() ? math::Color::white() : data.colors[point].getLinear();
        const float size = data.sizes.empty() ? 1.0F : data.sizes[point];
        const float rotation = data.rotations.empty() ? 0.0F : data.rotations[point];
        for (std::size_t corner = 0; corner < kPointVertices; ++corner) {
            const std::size_t vertex = point * kPointVertices + corner;
            mesh.positions[vertex] = data.points[point];
            mesh.uv0[vertex] = {static_cast<float>(corner), 0.0F};
            mesh.uv1[vertex] = {size, rotation};
            mesh.colors[vertex] = color;
        }
    }
}

void PointMesher3D::writeIndices(std::size_t capacity, std::vector<std::uint32_t>& indices) {
    constexpr std::array<std::uint32_t, kPointIndices> kCorners{0, 1, 3, 0, 3, 2};
    indices.clear();
    indices.reserve(capacity * kPointIndices);
    for (std::size_t point = 0; point < capacity; ++point) {
        for (const std::uint32_t corner : kCorners) {
            indices.push_back(static_cast<std::uint32_t>(point * kPointVertices) + corner);
        }
    }
}

} // namespace haylen::graphics3d
