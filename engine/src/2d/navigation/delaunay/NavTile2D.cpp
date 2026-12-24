#include "2d/navigation/delaunay/NavTile2D.hpp"

#include <algorithm>
#include <functional>
#include <ranges>
#include <stdexcept>
#include <utility>

#include "2d/navigation/delaunay/ConstrainedTriangulation2D.hpp"
#include "haylen/math/Geometry2D.hpp"
#include "haylen/math/Segment2D.hpp"

namespace haylen::navigation2d::delaunay {

void NavTile2D::clipAxis(const std::vector<math::Vec2>& input, std::vector<math::Vec2>& output, bool vertical, float limit, bool above) {
    output.clear();
    if (input.empty()) {
        return;
    }

    // clang-format off
    const auto coordinate = [vertical](math::Vec2 point) { return vertical ? point.x : point.y; };
    const auto inside = [&](math::Vec2 point) { return above ? coordinate(point) >= limit : coordinate(point) <= limit; };
    const auto cut = [&](math::Vec2 from, math::Vec2 to) {
        const float t = (limit - coordinate(from)) / (coordinate(to) - coordinate(from));
        const math::Vec2 point = math::Vec2::lerp(from, to, t);
        return vertical ? math::Vec2{limit, point.y} : math::Vec2{point.x, limit};
    };
    // clang-format on

    math::Vec2 previous = input.back();
    for (const math::Vec2 current : input) {
        if (inside(current)) {
            if (!inside(previous)) {
                output.push_back(cut(previous, current));
            }
            output.push_back(current);
        } else if (inside(previous)) {
            output.push_back(cut(previous, current));
        }
        previous = current;
    }
}

std::vector<math::Vec2> NavTile2D::clipOutline(std::span<const math::Vec2> points, math::Vec2 min, math::Vec2 max) {
    std::vector<math::Vec2> current(points.begin(), points.end());
    std::vector<math::Vec2> next;
    clipAxis(current, next, true, min.x, true);
    clipAxis(next, current, true, max.x, false);
    clipAxis(current, next, false, min.y, true);
    clipAxis(next, current, false, max.y, false);
    if (current.size() < 3) {
        current.clear();
    }

    return current;
}

std::vector<NavTile2D::Polygon> NavTile2D::clip(std::span<const Polygon> polygons, math::Vec2 min, math::Vec2 max) {
    const math::Rect2D rect = math::Rect2D::fromMinMax(min, max);
    std::vector<Polygon> clipped;
    for (const Polygon& polygon : polygons) {
        if (!math::Geometry2D::bounds(polygon.points).intersects(rect)) {
            continue;
        }

        std::vector<math::Vec2> points = clipOutline(polygon.points, min, max);
        if (!points.empty()) {
            clipped.push_back({.points = std::move(points), .area = polygon.area});
        }
    }

    return clipped;
}

NavTile2D::Mesh NavTile2D::build(math::Vec2 min, math::Vec2 max, std::span<const Polygon> sources, std::span<const std::vector<math::Vec2>> obstacles) {
    Mesh mesh;
    mesh.min = min;
    mesh.max = max;

    std::vector<math::Segment2D> segments;
    // clang-format off
    const auto addOutline = [&segments](std::span<const math::Vec2> outline) {
        for (std::size_t index = 0; index < outline.size(); ++index) {
            const math::Vec2 start = outline[index];
            const math::Vec2 end = outline[(index + 1) % outline.size()];
            if (start != end) {
                segments.push_back({start, end});
            }
        }
    };
    // clang-format on

    const std::array<math::Vec2, 4> corners{min, math::Vec2{max.x, min.y}, max, math::Vec2{min.x, max.y}};
    addOutline(corners);
    for (const Polygon& source : sources) {
        addOutline(source.points);
    }

    std::vector<std::vector<math::Vec2>> carved;
    for (const std::vector<math::Vec2>& obstacle : obstacles) {
        std::vector<math::Vec2> outline = clipOutline(obstacle, min, max);
        if (!outline.empty()) {
            addOutline(outline);
            carved.push_back(std::move(outline));
        }
    }

    // The polygon added last that holds a point gives its area, and an obstacle over it gives none.
    // clang-format off
    const std::function<std::uint8_t(math::Vec2)> areaAt = [&](math::Vec2 point) -> std::uint8_t {
        if (std::ranges::any_of(carved, [point](const std::vector<math::Vec2>& outline) { return math::Geometry2D::contains(outline, point); })) {
            return SourceGeometry2D::kNoneArea;
        }

        for (const Polygon& source : std::views::reverse(sources)) {
            if (math::Geometry2D::contains(source.points, point)) {
                return source.area;
            }
        }

        return SourceGeometry2D::kNoneArea;
    };
    // clang-format on

    ConstrainedTriangulation2D triangulation;
    triangulation.build(segments, areaAt);
    if (triangulation.getTriangles().size() > kMaxTriangles) {
        throw std::invalid_argument("A tile of a navigation mesh holds more than 16777216 triangles. Build the mesh with a smaller \"tileSize\".");
    }

    mesh.vertices = triangulation.getVertices();
    mesh.triangles.reserve(triangulation.getTriangles().size());
    for (const ConstrainedTriangulation2D::Triangle& triangle : triangulation.getTriangles()) {
        const std::array<std::int32_t, 3>& vertices = triangle.vertices;
        mesh.triangles.push_back({.vertices = {static_cast<std::uint32_t>(vertices[0]), static_cast<std::uint32_t>(vertices[1]), static_cast<std::uint32_t>(vertices[2])}, .neighbors = triangle.neighbors, .area = triangle.area});
    }

    return mesh;
}

} // namespace haylen::navigation2d::delaunay
