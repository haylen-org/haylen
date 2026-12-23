#pragma once

#include <algorithm>
#include <array>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <unordered_map>
#include <vector>

#include "haylen/3d/graphics/MeshData3D.hpp"
#include "haylen/math/Vec3.hpp"

namespace haylen::graphics3d {

// The triangles of a mesh over its positions: the vertices of one position share an id, so a seam of texture coordinates or of hard normals stays one surface.
class MeshTopology3D final {
  public:
    // The triangles around an edge between two positions, the first two of them and how many there are.
    struct Edge {
        std::array<std::uint32_t, 2> triangles{};
        std::uint32_t count = 0;
    };

    std::vector<std::uint32_t> positionIds{};
    std::vector<math::Vec3> positions{};
    std::vector<std::array<std::uint32_t, 3>> triangles{};
    std::unordered_map<std::uint64_t, Edge> edges{};
    std::vector<std::vector<std::uint32_t>> neighbors{};

    MeshTopology3D(const MeshData3D& mesh, std::span<const std::uint32_t> corners) {
        std::unordered_map<std::uint64_t, std::uint32_t> ids{};
        positionIds.reserve(mesh.positions.size());
        for (const math::Vec3 position : mesh.positions) {
            const auto [found, added] = ids.try_emplace(getPositionKey(position), static_cast<std::uint32_t>(positions.size()));
            if (added) {
                positions.push_back(position);
            }
            positionIds.push_back(found->second);
        }

        neighbors.resize(positions.size());
        triangles.reserve(corners.size() / 3);
        for (std::size_t corner = 0; corner + 2 < corners.size(); corner += 3) {
            const auto triangle = static_cast<std::uint32_t>(triangles.size());
            triangles.push_back({corners[corner], corners[corner + 1], corners[corner + 2]});
            for (std::size_t side = 0; side < 3; ++side) {
                const std::uint32_t from = positionIds[corners[corner + side]];
                const std::uint32_t to = positionIds[corners[corner + (side + 1) % 3]];
                if (from == to) {
                    continue;
                }

                Edge& edge = edges[getEdgeKey(from, to)];
                if (edge.count < 2) {
                    edge.triangles[edge.count] = triangle;
                }
                ++edge.count;
                addNeighbor(from, to);
                addNeighbor(to, from);
            }
        }
    }

    [[nodiscard]] static std::uint64_t getEdgeKey(std::uint32_t lhs, std::uint32_t rhs) noexcept {
        return (static_cast<std::uint64_t>(std::min(lhs, rhs)) << 32U) | std::max(lhs, rhs);
    }

    [[nodiscard]] const Edge& getEdge(std::uint32_t from, std::uint32_t to) const {
        return edges.at(getEdgeKey(from, to));
    }

    // The corners of the other triangle of an edge that two triangles hold, at the positions of the two corners of the triangle, once for each edge, or nothing for the second of the two triangles and for an edge that is not between two.
    [[nodiscard]] std::optional<std::array<std::uint32_t, 2>> findOtherSide(std::uint32_t triangle, const std::array<std::uint32_t, 2>& corners) const {
        const std::uint32_t from = positionIds[corners[0]];
        const std::uint32_t to = positionIds[corners[1]];
        if (from == to) {
            return std::nullopt;
        }

        const Edge& edge = getEdge(from, to);
        if (edge.count != 2 || edge.triangles[0] != triangle || edge.triangles[1] == triangle) {
            return std::nullopt;
        }

        std::array<std::uint32_t, 2> other{};
        for (const std::uint32_t vertex : triangles[edge.triangles[1]]) {
            if (positionIds[vertex] == from) {
                other[0] = vertex;
            } else if (positionIds[vertex] == to) {
                other[1] = vertex;
            }
        }
        return other;
    }

    // The position of the triangle that lies across the edge from the triangle.
    [[nodiscard]] std::uint32_t getOpposite(std::uint32_t triangle, std::uint32_t from, std::uint32_t to) const noexcept {
        for (const std::uint32_t vertex : triangles[triangle]) {
            const std::uint32_t position = positionIds[vertex];
            if (position != from && position != to) {
                return position;
            }
        }
        return from;
    }

    // The neighbors of the position along edges that only one triangle holds.
    [[nodiscard]] std::vector<std::uint32_t> getBorderNeighbors(std::uint32_t position) const {
        std::vector<std::uint32_t> border{};
        for (const std::uint32_t neighbor : neighbors[position]) {
            if (getEdge(position, neighbor).count != 2) {
                border.push_back(neighbor);
            }
        }
        return border;
    }

  private:
    [[nodiscard]] static std::uint64_t getPositionKey(math::Vec3 position) noexcept {
        // Positions that are the same bits share a key, and the rare keys that collide still meet as one position, which the weld of exact positions accepts.
        const std::uint64_t x = std::bit_cast<std::uint32_t>(position.x);
        const std::uint64_t y = std::bit_cast<std::uint32_t>(position.y);
        const std::uint64_t z = std::bit_cast<std::uint32_t>(position.z);
        return (x * 0x9E3779B97F4A7C15ULL) ^ (y * 0xC2B2AE3D27D4EB4FULL) ^ (z * 0x165667B19E3779F9ULL) ^ (z << 32U);
    }

    void addNeighbor(std::uint32_t position, std::uint32_t neighbor) {
        std::vector<std::uint32_t>& list = neighbors[position];
        if (std::ranges::find(list, neighbor) == list.end()) {
            list.push_back(neighbor);
        }
    }
};

} // namespace haylen::graphics3d
