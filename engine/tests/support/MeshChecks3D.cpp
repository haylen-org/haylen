#include "support/MeshChecks3D.hpp"

#include <cmath>
#include <cstdint>
#include <utility>

namespace haylen::test {

float MeshChecks3D::getVolume(const graphics3d::MeshData3D& mesh) {
    float volume = 0.0F;
    for (std::size_t corner = 0; corner + 2 < mesh.getIndexCount(); corner += 3) {
        const math::Vec3 a = mesh.positions[mesh.getCorner(corner)];
        const math::Vec3 b = mesh.positions[mesh.getCorner(corner + 1)];
        const math::Vec3 c = mesh.positions[mesh.getCorner(corner + 2)];
        volume += math::Vec3::dot(a, math::Vec3::cross(b, c)) / 6.0F;
    }
    return volume;
}

// Vertices that share a position share its key, so the seams of texture coordinates and of normals do not open the solid.
bool MeshChecks3D::isClosed(const graphics3d::MeshData3D& mesh) {
    std::map<Key, std::uint32_t> positions;
    std::map<std::pair<std::uint32_t, std::uint32_t>, int> edges;
    for (std::size_t corner = 0; corner + 2 < mesh.getIndexCount(); corner += 3) {
        const std::uint32_t triangle[3] = {keyOf(mesh, mesh.getCorner(corner), positions), keyOf(mesh, mesh.getCorner(corner + 1), positions), keyOf(mesh, mesh.getCorner(corner + 2), positions)};
        for (int side = 0; side < 3; ++side) {
            ++edges[{triangle[side], triangle[(side + 1) % 3]}];
        }
    }

    for (const auto& [edge, count] : edges) {
        const auto opposite = edges.find({edge.second, edge.first});
        if (count != 1 || opposite == edges.end() || opposite->second != 1) {
            return false;
        }
    }
    return true;
}

std::uint32_t MeshChecks3D::keyOf(const graphics3d::MeshData3D& mesh, std::uint32_t vertex, std::map<Key, std::uint32_t>& positions) {
    const math::Vec3 position = mesh.positions[vertex];
    const Key key{std::lround(position.x / kWeldStep), std::lround(position.y / kWeldStep), std::lround(position.z / kWeldStep)};
    return positions.try_emplace(key, static_cast<std::uint32_t>(positions.size())).first->second;
}

std::size_t MeshChecks3D::getTriangleCount(const graphics3d::MeshData3D& mesh) noexcept {
    return mesh.getIndexCount() / 3;
}

} // namespace haylen::test
