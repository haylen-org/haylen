#pragma once

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "haylen/3d/navigation/NavQueryFilter3D.hpp"
#include "haylen/3d/navigation/NavVolume3D.hpp"
#include "haylen/math/Box3D.hpp"
#include "haylen/math/Vec3.hpp"

namespace haylen::navigation3d {

// What a navigation volume holds once baked: the octree of its voxels, whose leaves are open or closed, the open leaves as cells with their areas, and the cells that each cell shares a face with. Coordinates count voxels from the smallest corner of the volume, and a node of level `n` spans `2^n` voxels on each side, of which only those within the `extent` of the volume belong to it, so a cell at its largest sides ends there.
struct NavVolume3D::State {
    enum class NodeKind : std::uint8_t {
        Branch,
        Open,
        Closed,
    };

    // A branch names the first of its eight children, which lie in a row in the order of their bits, x first, and an open leaf names its area and its cell.
    struct Node {
        NodeKind kind = NodeKind::Closed;
        std::uint8_t area = 0;
        std::uint32_t index = 0;

        friend bool operator==(const Node&, const Node&) = default;
    };

    using Voxel = std::array<std::uint32_t, 3>;

    // An open leaf: its smallest voxel, its level and its area.
    struct CellData {
        std::array<std::uint16_t, 3> min{};
        std::uint8_t level = 0;
        std::uint8_t area = kOpenArea;
    };

    // Where a line through the volume stopped, as a fraction of its length, with the face it met. A line that stopped at its start has no face.
    struct Trace {
        bool blocked = false;
        float fraction = 1.0F;
        math::Vec3 normal;
    };

    // How far inside its cell a point that snaps to a cell lies, in voxels.
    static constexpr float kNearestInset = 1.0e-3F;

    Settings settings;
    math::Vec3 origin;
    math::Box3D bounds;
    int levels = 0;
    Voxel extent{};
    std::vector<std::string> areas;
    std::vector<Node> nodes;
    std::vector<CellData> cells;
    std::vector<std::uint32_t> firstNeighbor;
    std::vector<std::uint32_t> neighbors;

    [[nodiscard]] std::uint8_t getArea(std::string_view name) const;

    [[nodiscard]] std::uint32_t getSide() const noexcept {
        return std::uint32_t{1} << static_cast<std::uint32_t>(levels);
    }

    // The voxel past the largest corner of a cell.
    [[nodiscard]] Voxel getCellEnd(const CellData& cell) const noexcept {
        const std::uint32_t size = std::uint32_t{1} << cell.level;
        return {std::min(cell.min[0] + size, extent[0]), std::min(cell.min[1] + size, extent[1]), std::min(cell.min[2] + size, extent[2])};
    }
    [[nodiscard]] math::Box3D getCellBox(std::uint32_t cell) const noexcept;

    // The open cell that holds a voxel, or nothing for a closed voxel or one outside the volume.
    [[nodiscard]] std::optional<std::uint32_t> locate(Voxel voxel) const noexcept;

    // The open cell that holds a point, or nothing.
    [[nodiscard]] std::optional<std::uint32_t> locate(math::Vec3 point) const noexcept;

    // The point itself in its open cell when the filter passes it, or the point of an open cell within the extents that lies closest to it, a hair inside that cell so it locates there again, with its cell.
    [[nodiscard]] std::optional<std::pair<std::uint32_t, math::Vec3>> findNearest(math::Vec3 point, math::Vec3 extents, const NavQueryFilter3D& filter) const;

    // Follows the straight line from the start to the end through the cells it crosses, and stops at the first one that is closed, that the filter excludes or whose area costs more than `maxCost`. A line that runs exactly through an edge or a corner of cells also checks the cells beside it, so it never slips between two closed cells.
    [[nodiscard]] Trace trace(math::Vec3 start, math::Vec3 end, const NavQueryFilter3D& filter, float maxCost) const noexcept;

    // Calls `visit` with every open cell that a box of voxels, from `min` up to but not including `max`, overlaps.
    template <typename Visit> void visitCells(Voxel min, Voxel max, Visit&& visit) const {
        visitNode(0, levels, {0, 0, 0}, min, max, visit);
    }

    // The coordinates of a point in voxels.
    [[nodiscard]] math::Vec3 toVoxels(math::Vec3 point) const noexcept {
        return (point - origin) / settings.cellSize;
    }

  private:
    template <typename Visit> void visitNode(std::uint32_t index, int level, Voxel nodeMin, Voxel min, Voxel max, Visit& visit) const {
        const Node node = nodes[index];
        const std::uint32_t size = std::uint32_t{1} << static_cast<std::uint32_t>(level);
        for (std::size_t axis = 0; axis < 3; ++axis) {
            if (nodeMin[axis] >= max[axis] || nodeMin[axis] + size <= min[axis]) {
                return;
            }
        }
        if (node.kind == NodeKind::Open) {
            visit(node.index);
            return;
        }
        if (node.kind == NodeKind::Closed) {
            return;
        }

        const std::uint32_t half = size >> 1U;
        for (std::uint32_t child = 0; child < 8; ++child) {
            const Voxel childMin{nodeMin[0] + (child & 1U) * half, nodeMin[1] + ((child >> 1U) & 1U) * half, nodeMin[2] + ((child >> 2U) & 1U) * half};
            visitNode(node.index + child, level - 1, childMin, min, max, visit);
        }
    }

    // The voxel of a coordinate along an axis, where a coordinate on the face between two voxels belongs to the one below it when the call asks for that one and to the one above it otherwise, and one outside the volume to no voxel, which is the largest number.
    [[nodiscard]] static std::uint32_t voxelOf(float coordinate, bool below, std::uint32_t side) noexcept;

    // The cell where a line begins, which a line that starts on a face takes ahead of it when it passes there and otherwise behind it, or nothing when the line may cross no cell that its start touches.
    [[nodiscard]] std::optional<std::uint32_t> locateStart(const std::array<float, 3>& begin, const std::array<float, 3>& delta, const NavQueryFilter3D& filter, float maxCost) const noexcept;

    // The normal of the face that a line in the direction meets along the axis.
    [[nodiscard]] static math::Vec3 faceNormal(std::size_t axis, float direction) noexcept;

    // Tells whether a line may cross a cell.
    [[nodiscard]] bool passes(std::optional<std::uint32_t> cell, const NavQueryFilter3D& filter, float maxCost) const noexcept;
};

} // namespace haylen::navigation3d
