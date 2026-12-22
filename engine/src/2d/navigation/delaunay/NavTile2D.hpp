#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

#include "haylen/2d/navigation/SourceGeometry2D.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/math/Vec2.hpp"

namespace haylen::navigation2d::delaunay {

// A tile of a navigation mesh of 2D: the polygons of its geometry clipped to its rectangle, and the constrained triangulation of their outlines, of the outlines of the obstacles that reach it and of its rectangle, which keeps the triangles of every area but `none` outside the obstacles. Tiles build alone, so they build in parallel and an obstacle rebuilds only the tiles it touches.
class NavTile2D final {
  public:
    using Polygon = SourceGeometry2D::Polygon;

    // Vertices run counterclockwise in a y-up frame, which is clockwise on screen. The neighbor at index `i` shares the side from vertex `i` to vertex `i + 1` inside the tile, and -1 marks a wall or the border of the tile.
    struct Triangle {
        std::array<std::uint32_t, 3> vertices{};
        std::array<std::int32_t, 3> neighbors{-1, -1, -1};
        std::uint8_t area = 0;
    };

    struct Mesh {
        math::Vec2 min;
        math::Vec2 max;
        std::uint32_t generation = 0;
        std::vector<math::Vec2> vertices;
        std::vector<Triangle> triangles;
    };

    // The most triangles that a tile holds, so the reference of a polygon keeps its tile, its generation and its triangle in 64 bits.
    static constexpr std::size_t kMaxTriangles = std::size_t{1} << 24U;

    // Clips every polygon that reaches the box from `min` to `max` to it, keeping their order and areas.
    [[nodiscard]] static std::vector<Polygon> clip(std::span<const Polygon> polygons, math::Vec2 min, math::Vec2 max);
    [[nodiscard]] static std::vector<math::Vec2> clipOutline(std::span<const math::Vec2> points, math::Vec2 min, math::Vec2 max);

    // Triangulates the clipped polygons and obstacle outlines of the tile from `min` to `max`. Throws `std::invalid_argument` for a tile whose triangles do not fit in it.
    [[nodiscard]] static Mesh build(math::Vec2 min, math::Vec2 max, std::span<const Polygon> sources, std::span<const std::vector<math::Vec2>> obstacles);

  private:
    // Clips an outline to the side of a line of one axis where the coordinate lies at or above, or at or below, the limit, setting the coordinate of every cut to the limit exactly.
    static void clipAxis(const std::vector<math::Vec2>& input, std::vector<math::Vec2>& output, bool vertical, float limit, bool above);
};

} // namespace haylen::navigation2d::delaunay
