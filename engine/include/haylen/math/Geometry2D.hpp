#pragma once

#include <cstdint>
#include <optional>
#include <span>
#include <vector>

#include "haylen/math/Circle2D.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/math/Segment2D.hpp"
#include "haylen/math/Vec2.hpp"

namespace haylen::math {

// Intersection tests and polygon algorithms on the math types.
class Geometry2D final {
  public:
    [[nodiscard]] static bool intersects(const Circle2D& lhs, const Circle2D& rhs) noexcept;
    [[nodiscard]] static bool intersects(const Circle2D& circle, const Rect2D& rect) noexcept;
    [[nodiscard]] static std::optional<Vec2> intersection(const Segment2D& lhs, const Segment2D& rhs) noexcept;
    [[nodiscard]] static Vec2 closestPoint(const Segment2D& segment, Vec2 point) noexcept;
    [[nodiscard]] static float distanceToSegment(const Segment2D& segment, Vec2 point) noexcept;

    [[nodiscard]] static bool contains(std::span<const Vec2> polygon, Vec2 point) noexcept;
    [[nodiscard]] static float signedArea(std::span<const Vec2> polygon) noexcept;
    [[nodiscard]] static Vec2 centroid(std::span<const Vec2> polygon) noexcept;
    [[nodiscard]] static bool isConvex(std::span<const Vec2> polygon) noexcept;
    [[nodiscard]] static Rect2D bounds(std::span<const Vec2> points) noexcept;
    [[nodiscard]] static std::vector<Vec2> convexHull(std::span<const Vec2> points);

    // Triangulates a simple polygon in either winding and returns counter-clockwise triangle indices.
    [[nodiscard]] static std::vector<std::uint32_t> triangulate(std::span<const Vec2> polygon);

    // Triangulates a shape of outlines that fill by the nonzero rule, so an outline wound opposite to the outline around it cuts a hole, and returns counter-clockwise triangle indices into its points counted outline after outline.
    [[nodiscard]] static std::vector<std::uint32_t> triangulate(std::span<const std::vector<Vec2>> shape);
};

} // namespace haylen::math
