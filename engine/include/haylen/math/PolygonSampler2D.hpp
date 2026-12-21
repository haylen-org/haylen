#pragma once

#include <array>
#include <span>
#include <vector>

#include "haylen/math/Rect2D.hpp"
#include "haylen/math/Vec2.hpp"

namespace haylen::math {

class Random;

// Picks random points spread evenly over a shape and tells whether a point lies inside it. The shape takes outlines as `Polygon2D` does, where an outline wound opposite to the one around it is a hole.
class PolygonSampler2D final {
  public:
    // Throws `std::invalid_argument` when the outlines enclose no area.
    explicit PolygonSampler2D(std::span<const std::vector<Vec2>> outlines);

    [[nodiscard]] float getArea() const noexcept {
        return area;
    }
    [[nodiscard]] Rect2D getBounds() const noexcept {
        return bounds;
    }

    [[nodiscard]] bool contains(Vec2 point) const noexcept;
    [[nodiscard]] Vec2 getRandomPoint(Random& random) const noexcept;

  private:
    std::vector<std::vector<Vec2>> shape;
    std::vector<std::array<Vec2, 3>> triangles;
    std::vector<float> cumulativeAreas;
    Rect2D bounds{};
    float area = 0.0F;
};

} // namespace haylen::math
