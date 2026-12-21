#pragma once

#include <vector>

#include "haylen/math/Rect2D.hpp"
#include "haylen/math/Vec2.hpp"

namespace haylen::math {

// The Voronoi diagram of a point set inside a rectangle, built from the Delaunay triangulation of the points. Cell `i` holds every position closer to point `i` than to any other point, as a convex outline wound with a positive signed area, so `Delaunay2D::findNearest` finds the cell that holds a position. Duplicate points get empty cells.
class Voronoi2D final {
  public:
    static constexpr int kMaxRelaxIterations = 1000;

    // Throws `std::invalid_argument` for a count of relaxation iterations outside 0 to `kMaxRelaxIterations`.
    static void requireIterations(int iterations);

    // Throws `std::invalid_argument` when a point or the area is not finite.
    Voronoi2D(std::vector<Vec2> sites, const Rect2D& area);

    [[nodiscard]] const std::vector<std::vector<Vec2>>& getCells() const noexcept {
        return cells;
    }

    // Moves every point to the centroid of its cell, `iterations` times, which evens out the spacing while keeping the points random. This is Lloyd relaxation.
    [[nodiscard]] static std::vector<Vec2> relax(std::vector<Vec2> sites, const Rect2D& area, int iterations);

  private:
    // Keeps the part of a convex outline that is at least as close to `site` as to `other`.
    [[nodiscard]] static std::vector<Vec2> clip(const std::vector<Vec2>& outline, Vec2 site, Vec2 other);

    std::vector<std::vector<Vec2>> cells;
};

} // namespace haylen::math
