#include "haylen/3d/procedural/Geometry3D.hpp"

#include <array>

namespace haylen::procedural3d {

void Geometry3D::addTriangle(const std::array<std::uint32_t, 3>& vertices) {
    const math::Vec3 first = positions[vertices[0]];
    const math::Vec3 second = positions[vertices[1]];
    const math::Vec3 third = positions[vertices[2]];
    if (first != second && second != third && third != first) {
        indices.insert(indices.end(), vertices.begin(), vertices.end());
    }
}

void Geometry3D::closeGroup(std::uint32_t material) {
    const std::uint32_t first = groups.empty() ? 0 : groups.back().firstIndex + groups.back().indexCount;
    const auto total = static_cast<std::uint32_t>(indices.size());
    if (total > first) {
        groups.push_back({first, total - first, material});
    }
}

void Geometry3D::completeNormals() {
    std::vector<bool> missing(normals.size());
    bool any = false;
    for (std::size_t vertex = 0; vertex < normals.size(); ++vertex) {
        missing[vertex] = normals[vertex].isZero();
        any = any || missing[vertex];
    }

    if (!any) {
        return;
    }

    for (std::size_t corner = 0; corner + 2 < indices.size(); corner += 3) {
        const std::array<std::uint32_t, 3> triangle{indices[corner], indices[corner + 1], indices[corner + 2]};
        const math::Vec3 area = math::Vec3::cross(positions[triangle[1]] - positions[triangle[0]], positions[triangle[2]] - positions[triangle[0]]);
        for (const std::uint32_t vertex : triangle) {
            if (missing[vertex]) {
                normals[vertex] += area;
            }
        }
    }

    for (std::size_t vertex = 0; vertex < normals.size(); ++vertex) {
        if (missing[vertex]) {
            normals[vertex] = normals[vertex].isZero() ? math::Vec3::up() : normals[vertex].getNormalized();
        }
    }
}

} // namespace haylen::procedural3d
