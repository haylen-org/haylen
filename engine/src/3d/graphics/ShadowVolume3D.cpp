#include "3d/graphics/ShadowVolume3D.hpp"

#include <bit>
#include <stdexcept>
#include <unordered_map>

#include "haylen/core/Fnv1a.hpp"

namespace haylen::graphics3d {

ShadowVolume3D::Geometry ShadowVolume3D::build(const MeshData3D& data) {
    std::unordered_map<PlaceKey, std::uint32_t, PlaceHash> places;
    std::vector<std::uint32_t> placeOfVertex(data.positions.size());
    for (std::size_t vertex = 0; vertex < data.positions.size(); ++vertex) {
        const auto [found, added] = places.try_emplace(makeKey(data.positions[vertex]), static_cast<std::uint32_t>(places.size()));
        placeOfVertex[vertex] = found->second;
    }

    // A pair of places keys its edge whatever way a triangle runs along it, and the second triangle of an edge runs along it the other way.
    Geometry geometry;
    std::unordered_map<std::uint64_t, EdgeEntry> edges;
    std::uint32_t triangles = 0;
    for (const MeshData3D::Submesh& submesh : data.getSubmeshes()) {
        for (std::uint32_t first = submesh.firstIndex; first + 2 < submesh.firstIndex + submesh.indexCount; first += 3) {
            const std::array<std::uint32_t, 3> corners{data.getCorner(first), data.getCorner(first + 1), data.getCorner(first + 2)};
            const math::Vec3 a = data.positions[corners[0]];
            const math::Vec3 across = math::Vec3::cross(data.positions[corners[1]] - a, data.positions[corners[2]] - a);
            const math::Vec3 normal = across.isZero() ? math::Vec3{} : across.getNormalized();
            for (const std::uint32_t corner : corners) {
                const math::Vec3 position = data.positions[corner];
                geometry.vertices.insert(geometry.vertices.end(), {position.x, position.y, position.z, normal.x, normal.y, normal.z});
            }

            const std::uint32_t base = triangles * 3;
            geometry.indices.insert(geometry.indices.end(), {base, base + 1, base + 2});
            for (std::uint32_t corner = 0; corner < 3; ++corner) {
                const std::uint32_t from = placeOfVertex[corners[corner]];
                const std::uint32_t to = placeOfVertex[corners[(corner + 1) % 3]];
                const std::uint64_t key = from < to ? (static_cast<std::uint64_t>(from) << 32U) | to : (static_cast<std::uint64_t>(to) << 32U) | from;
                const auto [found, added] = edges.try_emplace(key, EdgeEntry{.triangle = triangles, .corner = corner, .end = to});
                if (added) {
                    continue;
                }

                EdgeEntry& entry = found->second;
                if (entry.joined) {
                    throw std::invalid_argument("A mesh that keeps a shadow volume must be closed, but an edge of it joins more than two triangles.");
                }

                if (entry.end != from) {
                    throw std::invalid_argument("A mesh that keeps a shadow volume must face one way, but two of its triangles run the same way along their edge.");
                }

                // The first triangle runs from a to b and the second from b to a, so these two triangles face out of the volume while one of the two faces the light.
                entry.joined = true;
                const std::uint32_t a1 = entry.triangle * 3 + entry.corner;
                const std::uint32_t b1 = entry.triangle * 3 + (entry.corner + 1) % 3;
                const std::uint32_t b2 = base + corner;
                const std::uint32_t a2 = base + (corner + 1) % 3;
                geometry.indices.insert(geometry.indices.end(), {a1, b2, b1, a1, a2, b2});
            }

            ++triangles;
        }
    }

    for (const auto& [key, entry] : edges) {
        if (!entry.joined) {
            throw std::invalid_argument("A mesh that keeps a shadow volume must be closed, but an edge of it borders one triangle alone.");
        }
    }

    return geometry;
}

std::size_t ShadowVolume3D::PlaceHash::operator()(const PlaceKey& key) const noexcept {
    core::Fnv1a<std::uint64_t> hash;
    for (const std::uint32_t bits : key.bits) {
        hash.mix(bits);
    }

    return static_cast<std::size_t>(hash.getValue());
}

ShadowVolume3D::PlaceKey ShadowVolume3D::makeKey(math::Vec3 position) noexcept {
    return {{std::bit_cast<std::uint32_t>(position.x + 0.0F), std::bit_cast<std::uint32_t>(position.y + 0.0F), std::bit_cast<std::uint32_t>(position.z + 0.0F)}};
}

} // namespace haylen::graphics3d
