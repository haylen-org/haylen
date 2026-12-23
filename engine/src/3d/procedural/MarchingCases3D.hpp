#pragma once

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <utility>

namespace haylen::procedural3d {

// The triangles that marching cubes put into a cell for each choice of its corners inside the solid, which the extraction on the CPU and the compute programs of the metaballs share.
class MarchingCases3D final {
  public:
    static constexpr int kCorners = 8;
    static constexpr int kEdges = 12;

    // The corners of a cell carry their steps along x, y and z in their three bits. An edge runs from its corner along its axis.
    struct Edge {
        int corner = 0;
        int axis = 0;
    };

    // The edges that the triangles of a cell take, three for each triangle, for one choice of the corners inside the solid.
    struct Case {
        std::array<std::uint8_t, 36> edges{};
        int count = 0;
    };

    MarchingCases3D() = delete;

    // The case of a cell by its corners inside the solid, a bit for each one, and the twelve edges of a cell.
    [[nodiscard]] static const std::array<Case, 256>& getCases() noexcept;
    [[nodiscard]] static const std::array<Edge, kEdges>& getEdges() noexcept;

  private:
    // The corners of the six faces of a cell, each in the order that runs counter-clockwise seen from outside the cell.
    static constexpr std::array<std::array<int, 4>, 6> kFaces{{{0, 4, 6, 2}, {1, 3, 7, 5}, {0, 1, 5, 4}, {2, 6, 7, 3}, {0, 2, 3, 1}, {4, 5, 7, 6}}};

    [[nodiscard]] static constexpr int findEdge(int from, int to) {
        const int axis = (from ^ to) == 1 ? 0 : ((from ^ to) == 2 ? 1 : 2);
        return axis * 4 + getPlaceOnAxis(std::min(from, to), axis);
    }

    // The place of a corner among the four that start an edge along the axis.
    [[nodiscard]] static constexpr int getPlaceOnAxis(int corner, int axis) {
        const int x = corner & 1;
        const int y = (corner >> 1) & 1;
        const int z = (corner >> 2) & 1;
        if (axis == 0) {
            return y + z * 2;
        }

        return axis == 1 ? x + z * 2 : x + y * 2;
    }

    [[nodiscard]] static constexpr Edge getEdge(int edge) {
        const int axis = edge / 4;
        for (int corner = 0; corner < kCorners; ++corner) {
            if (((corner >> axis) & 1) == 0 && getPlaceOnAxis(corner, axis) == edge % 4) {
                return {corner, axis};
            }
        }

        return {};
    }

    // The surface crosses each face of a cell in lines that part the corners inside the solid from the others. Every run of inside corners around the face takes a line of its own, a rule that both cells of the face follow, so their triangles meet without a crack. The lines of the six faces join into loops, and each loop becomes a fan of triangles.
    [[nodiscard]] static constexpr Case makeCase(unsigned inside) {
        std::array<int, kEdges> next{};
        next.fill(-1);
        for (const std::array<int, 4>& face : kFaces) {
            for (std::size_t side = 0; side < 4; ++side) {
                const int corner = face[side];
                const int previous = face[(side + 3) % 4];
                if (((inside >> corner) & 1U) == 0 || ((inside >> previous) & 1U) != 0) {
                    continue;
                }

                std::size_t last = side;
                while (((inside >> face[(last + 1) % 4]) & 1U) != 0) {
                    ++last;
                }
                next[static_cast<std::size_t>(findEdge(previous, corner))] = findEdge(face[last % 4], face[(last + 1) % 4]);
            }
        }

        Case result;
        for (int start = 0; start < kEdges; ++start) {
            if (next[static_cast<std::size_t>(start)] < 0) {
                continue;
            }

            int second = std::exchange(next[static_cast<std::size_t>(start)], -1);
            int third = std::exchange(next[static_cast<std::size_t>(second)], -1);
            while (third != start) {
                for (const int edge : {start, second, third}) {
                    result.edges[static_cast<std::size_t>(result.count++)] = static_cast<std::uint8_t>(edge);
                }

                second = third;
                third = std::exchange(next[static_cast<std::size_t>(second)], -1);
            }
        }

        return result;
    }

    [[nodiscard]] static constexpr std::array<Case, 256> makeCases() {
        std::array<Case, 256> cases{};
        for (unsigned inside = 0; inside < cases.size(); ++inside) {
            cases[inside] = makeCase(inside);
        }

        return cases;
    }

    [[nodiscard]] static constexpr std::array<Edge, kEdges> makeEdges() {
        std::array<Edge, kEdges> edges{};
        for (int edge = 0; edge < kEdges; ++edge) {
            edges[static_cast<std::size_t>(edge)] = getEdge(edge);
        }

        return edges;
    }
};

inline const std::array<MarchingCases3D::Case, 256>& MarchingCases3D::getCases() noexcept {
    static constexpr std::array<Case, 256> kCases = makeCases();
    return kCases;
}

inline const std::array<MarchingCases3D::Edge, MarchingCases3D::kEdges>& MarchingCases3D::getEdges() noexcept {
    static constexpr std::array<Edge, kEdges> kEdgeList = makeEdges();
    return kEdgeList;
}

} // namespace haylen::procedural3d
