#pragma once

#include <array>
#include <concepts>
#include <optional>

#include "haylen/2d/spatial/Cell2D.hpp"
#include "haylen/2d/spatial/CellGrid2D.hpp"
#include "haylen/math/Ray2D.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/spatial/GridRay.hpp"

namespace haylen::spatial2d {

// Walks the cells that a ray crosses on a grid of equal cells whose first cell starts at the world origin, through `spatial::GridRay`. A ray through the exact corner of four cells steps along x first.
class GridRay2D final {
  public:
    struct Hit {
        Cell2D cell;
        math::Vec2 point{};
        math::Vec2 normal{};
        float distance = 0.0F;
    };

    // Calls `visit(cell, distance, normal)` for every crossed cell in order, with the distance where the ray enters the cell and the normal of the side it enters through, which is zero for the cell of the origin. Visiting stops when `visit` returns `false` or the ray ends, so the ray needs a finite length within the 32-bit range of cells and the cells a positive size, or it throws `std::invalid_argument`.
    template <typename Visit> static void traverse(const math::Ray2D& ray, math::Vec2 cellSize, Visit&& visit) {
        // clang-format off
        spatial::GridRay<math::Rect2D>::traverse(ray, cellSize, [&visit](const std::array<int, 2>& cell, float distance, math::Vec2 normal) {
            return visit(Cell2D{cell[0], cell[1]}, distance, normal);
        });
        // clang-format on
    }

    // Returns the first crossed cell for which `blocked(cell)` is `true`. A ray that starts in a blocked cell hits it at distance zero with a zero normal.
    template <typename Blocked>
        requires std::predicate<Blocked&, Cell2D>
    [[nodiscard]] static std::optional<Hit> cast(const math::Ray2D& ray, math::Vec2 cellSize, Blocked&& blocked) {
        std::optional<Hit> hit;
        // clang-format off
        traverse(ray, cellSize, [&](Cell2D cell, float distance, math::Vec2 normal) {
            if (!blocked(cell)) {
                return true;
            }

            hit = Hit{cell, ray.at(distance), normal, distance};
            return false;
        });
        // clang-format on
        return hit;
    }

    // Casts against the solid cells of a grid. The ray only travels while it is over the grid, so its length may be infinite, and it enters a grid from outside through the side of the grid. Throws `std::invalid_argument` for cells without a positive and finite size, even when the ray misses the grid.
    [[nodiscard]] static std::optional<Hit> cast(const math::Ray2D& ray, math::Vec2 cellSize, const CellGrid2D& grid);
};

} // namespace haylen::spatial2d
