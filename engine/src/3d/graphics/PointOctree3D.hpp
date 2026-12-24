#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>
#include <vector>

#include "haylen/math/Vec3.hpp"

namespace haylen::graphics3d {

// The octree that splits a large cloud of points into nodes, whose root holds a few points spread over the whole cloud and whose every child holds more of them in one octant of the cube of its parent. No point lies in two nodes, so a view draws the nodes near its camera with every node above them and sees the cloud as dense as its distance asks for.
//
// The nodes stand level by level from the root and the points in the order of their nodes, so the table of a file needs only four bytes for each node: the octants that hold a child, the spacing of its points and their count in two bytes, the lower one first. Where the points and the children of a node start follows from the nodes before it.
class PointOctree3D final {
  public:
    static constexpr std::size_t kMaxPoints = std::size_t{1} << 27U;
    static constexpr std::size_t kMaxNodePoints = 4096;

    // The most nodes of one octree, room for `kMaxPoints` points in nodes of 256, which `build` and `read` both hold to, so every octree that Haylen writes reads again.
    static constexpr std::size_t kMaxNodes = std::size_t{1} << 19U;
    static constexpr std::size_t kNodeBytes = 4;

    // The finest grid of the root cube, of `2^kMaxLevel` cells along each axis, and the deepest node, whose cube holds so few of its cells that no node below it is ever needed.
    static constexpr int kMaxLevel = 21;
    static constexpr int kMaxDepth = 17;

    // A node and its cube, whose points lie one in each cell of the grid that splits the cube of the root `2^level` times along each axis. Its children follow one another from `firstChild`, one for each bit of `children`, whose bit is `x + 2y + 4z` of its octant.
    struct Node {
        math::Vec3 corner{};
        float size = 0.0F;
        std::uint32_t firstPoint = 0;
        std::uint32_t firstChild = 0;
        std::uint16_t count = 0;
        std::uint8_t children = 0;
        std::uint8_t level = 0;
        std::uint8_t depth = 0;
    };

    struct Build;

    PointOctree3D() = default;

    // Builds the octree of a cloud on any thread. Points that share a cell of the finest grid, about half a millionth of the longest side of the cloud wide, count as the first of them. Throws `std::invalid_argument` for no points, for more than `kMaxPoints`, for points that split into more than `kMaxNodes` nodes and for a point that is not finite.
    [[nodiscard]] static Build build(std::span<const math::Vec3> points);

    // Reads the table of a file with the cube of its root and the count of its points, and throws `std::runtime_error` with a sentence that names the file for a table that no octree writes.
    [[nodiscard]] static PointOctree3D read(std::span<const std::uint8_t> table, std::size_t points, math::Vec3 corner, float size, std::string_view file);
    [[nodiscard]] std::vector<std::uint8_t> write() const;

    // The nodes, the root first and every other one after its parent.
    [[nodiscard]] std::span<const Node> getNodes() const noexcept {
        return nodes;
    }
    [[nodiscard]] std::size_t getPointCount() const noexcept {
        return nodes.empty() ? 0 : std::size_t{nodes.back().firstPoint} + nodes.back().count;
    }

    // The distance between the points of a node in the space of the cloud.
    [[nodiscard]] float getSpacing(const Node& node) const noexcept;

  private:
    // The points that a node shares with the nodes below it until it picks its own.
    struct Task {
        std::size_t first = 0;
        std::size_t count = 0;
    };

    // A point by the cell of the finest grid that it lies in, whose number interleaves the bits of the three axes, so the points of every cube of the octree stand together.
    struct Cell {
        std::uint64_t code = 0;
        std::uint32_t point = 0;
    };

    // A child with fewer points than this joins its parent while the parent has room, so few nodes are nearly empty.
    static constexpr std::size_t kMinNodePoints = 256;

    // The share of the cells of a grid that random points fill when there are as many cells as points, by which a node that keeps every point of its cube tells how far apart they lie.
    static constexpr double kFilledShare = 0.63;

    [[nodiscard]] static std::vector<Cell> findCells(std::span<const math::Vec3> points, math::Vec3 corner, float size);

    // How many cells of the grid of each level hold a point.
    [[nodiscard]] static std::array<std::size_t, kMaxLevel + 1> countCells(std::span<const Cell> cells) noexcept;

    // Moves one point of each cell of the grid of a level to the order, the one nearest to the middle of the cell, and returns how many points stay in front of the cells.
    [[nodiscard]] static std::size_t pick(std::span<Cell> cells, int level, std::vector<std::uint32_t>& order);
    [[nodiscard]] static std::uint64_t getMiss(std::uint64_t code, int level) noexcept;
    [[nodiscard]] static std::uint64_t spread(std::uint64_t value) noexcept;
    [[nodiscard]] static std::uint64_t gather(std::uint64_t code) noexcept;

    // Fills one node from its cells and appends its children.
    void split(std::size_t index, std::span<Cell> cells, std::vector<Task>& tasks, std::vector<std::uint32_t>& order);
    void addChild(std::size_t parent, std::size_t octant);
    [[noreturn]] static void refuse(std::string_view file);

    std::vector<Node> nodes;
};

// An octree with the points of its nodes one after another, each by its place in the cloud that it was built from.
struct PointOctree3D::Build {
    PointOctree3D octree{};
    std::vector<std::uint32_t> order{};
};

} // namespace haylen::graphics3d
