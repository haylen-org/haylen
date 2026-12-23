#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <optional>
#include <span>
#include <vector>

#include "2d/navigation/delaunay/BucketGrid2D.hpp"
#include "2d/navigation/delaunay/MeshLink2D.hpp"
#include "2d/navigation/delaunay/NavTile2D.hpp"
#include "haylen/2d/navigation/NavQueryFilter2D.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/math/Segment2D.hpp"
#include "haylen/math/Vec2.hpp"

namespace haylen::navigation2d::delaunay {

// The graph that the queries of a navigation mesh of 2D walk: a node for every triangle of every tile, the edges between triangles of a tile, between triangles that meet across the border of two tiles and along links, the walls, which are the sides that lead nowhere, the borders between areas, and the grids that find nodes, walls and borders by place. It is made again from the tiles whenever a tile or a link changes.
class NavGraph2D final {
  public:
    // A triangle with its corners counterclockwise in a y-up frame, its tile, its index in the tile, its edges and its area.
    struct Node {
        std::array<math::Vec2, 3> corners{};
        std::uint32_t tile = 0;
        std::uint32_t triangle = 0;
        std::uint32_t firstEdge = 0;
        std::uint32_t edgeCount = 0;
        std::uint8_t area = 0;
    };

    // A portal leaves its node across the part of its side from `right` to `left`, which lies on its side `side`. A link leaves at `right` and lands at `left`, with the id and the area of its link.
    struct Edge {
        std::uint32_t to = 0;
        std::uint32_t link = 0;
        std::uint8_t side = 0;
        std::uint8_t area = 0;
        math::Vec2 right;
        math::Vec2 left;
    };

    // A side where two triangles of different areas meet, with the area on its left and the one on its right in a y-up frame.
    struct AreaBorder {
        math::Segment2D side;
        std::uint8_t left = 0;
        std::uint8_t right = 0;
    };

    // A point of the graph and its node.
    struct Nearest {
        std::uint32_t node = 0;
        math::Vec2 point;
    };

    static constexpr std::uint32_t kNoNode = std::numeric_limits<std::uint32_t>::max();

    // Points closer than this to a triangle still count as inside it.
    static constexpr float kEdgeTolerance = 1e-3F;

    void build(std::span<const NavTile2D::Mesh> tiles, std::span<const MeshLink2D> links, const math::Rect2D& bounds);

    [[nodiscard]] const std::vector<Node>& getNodes() const noexcept {
        return nodes;
    }
    [[nodiscard]] std::span<const Edge> getEdges(std::uint32_t node) const noexcept {
        const Node& current = nodes[node];
        return std::span<const Edge>(edges).subspan(current.firstEdge, current.edgeCount);
    }
    [[nodiscard]] const Edge& getEdge(std::uint32_t index) const noexcept {
        return edges[index];
    }
    [[nodiscard]] std::uint32_t getEdgeIndex(std::uint32_t node) const noexcept {
        return nodes[node].firstEdge;
    }
    [[nodiscard]] std::size_t getEdgeCount() const noexcept {
        return edges.size();
    }
    [[nodiscard]] const std::vector<math::Segment2D>& getWalls() const noexcept {
        return walls;
    }
    [[nodiscard]] const std::vector<AreaBorder>& getAreaBorders() const noexcept {
        return areaBorders;
    }

    // The reference of a node holds its tile, the generation of the tile and its triangle, so it stays valid until its tile rebuilds.
    [[nodiscard]] std::uint64_t getReference(std::uint32_t node) const noexcept;
    [[nodiscard]] std::uint32_t findReference(std::uint64_t reference) const noexcept;

    [[nodiscard]] bool isInside(std::uint32_t node, math::Vec2 point) const noexcept;
    [[nodiscard]] math::Vec2 getClosestPoint(std::uint32_t node, math::Vec2 point) const noexcept;
    [[nodiscard]] float getArea(std::uint32_t node) const noexcept;

    // The node that holds the point and that the filter passes, or `kNoNode`.
    [[nodiscard]] std::uint32_t findNode(math::Vec2 point, const NavQueryFilter2D& filter) const noexcept;

    // The point of a node that the filter passes closest to the point within the extents around it, half the size of a box.
    [[nodiscard]] std::optional<Nearest> findNearest(math::Vec2 point, math::Vec2 extents, const NavQueryFilter2D& filter, std::vector<std::uint32_t>& found) const;

    // Fills the list with the walls whose bounds reach the area.
    void collectWalls(const math::Rect2D& area, std::vector<std::uint32_t>& found) const;

    // Fills the list with the area borders whose bounds reach the area.
    void collectAreaBorders(const math::Rect2D& area, std::vector<std::uint32_t>& found) const;

  private:
    // A side of a triangle on a border line of the grid of tiles, from `low` to `high` along the line.
    struct BorderSide {
        std::uint64_t line = 0;
        float low = 0.0F;
        float high = 0.0F;
        std::uint32_t node = 0;
        std::uint8_t side = 0;
    };

    // A pending edge, with the node it leaves.
    struct Pending {
        std::uint32_t from = 0;
        Edge edge;
    };

    // Returns the border line that the side lies on as a key of its axis and coordinate, or nothing for a side inside the tile.
    [[nodiscard]] static std::optional<std::uint64_t> findBorderLine(math::Vec2 min, math::Vec2 max, math::Vec2 start, math::Vec2 end) noexcept;
    [[nodiscard]] static math::Vec2 pointOnLine(std::uint64_t line, float along) noexcept;
    [[nodiscard]] static float alongLine(std::uint64_t line, math::Vec2 point) noexcept;

    void connectBorders(std::vector<BorderSide>& borders, std::vector<Pending>& pending);
    void connectLinks(std::span<const MeshLink2D> links, std::vector<Pending>& pending);

    std::vector<Node> nodes;
    std::vector<Edge> edges;
    std::vector<math::Segment2D> walls;
    std::vector<AreaBorder> areaBorders;
    std::vector<std::uint32_t> tileFirstNodes;
    std::vector<std::uint32_t> tileGenerations;
    BucketGrid2D nodeGrid;
    BucketGrid2D wallGrid;
    BucketGrid2D borderGrid;
};

} // namespace haylen::navigation2d::delaunay
