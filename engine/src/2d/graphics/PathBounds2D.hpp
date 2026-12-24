#pragma once

#include <array>

#include "haylen/2d/graphics/Path2D.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/math/Vec2.hpp"

namespace haylen::graphics2d {

// Measures the rectangle around a path from the points where its lines, curves and arcs turn, so it is exact without flattening them and allocates nothing.
class PathBounds2D final {
  public:
    // Returns the smallest rectangle around the lines, curves and arcs of the path, and an empty one at the origin for a path without any.
    [[nodiscard]] static math::Rect2D measure(const Path2D& path);

  private:
    // The four points of a cubic curve.
    using Cubic = std::array<math::Vec2, 4>;

    void moveTo(math::Vec2 point) noexcept;
    void lineTo(math::Vec2 point) noexcept;
    void quadraticTo(math::Vec2 control, math::Vec2 point) noexcept;
    void cubicTo(math::Vec2 first, math::Vec2 second, math::Vec2 point) noexcept;
    void arc(const Path2D::Arc& part) noexcept;
    void close() noexcept;

    // Starts an outline where the command goes on from, unless one is open.
    void begin() noexcept;
    void add(math::Vec2 point) noexcept;

    // Adds the points of the curve where one of its coordinates, given at each of the four points, turns.
    void addTurns(const Cubic& curve, const std::array<double, 4>& values) noexcept;

    // Adds the point of the curve at the share `numerator / denominator` of its way when it lies between the ends.
    void addAt(const Cubic& curve, double numerator, double denominator) noexcept;

    math::Vec2 low{};
    math::Vec2 high{};
    bool found = false;

    // The point that the next command goes on from, the start of the open outline and whether one is open.
    math::Vec2 from{};
    math::Vec2 origin{};
    bool open = false;
};

} // namespace haylen::graphics2d
