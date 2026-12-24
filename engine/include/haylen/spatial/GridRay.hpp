#pragma once

#include <array>
#include <cmath>
#include <cstddef>
#include <limits>
#include <stdexcept>

#include "haylen/spatial/Space.hpp"

namespace haylen::spatial {

// Walks the cells that a ray crosses on a grid of equal cells whose first cell starts at the world origin, with the digital differential analyzer of Amanatides and Woo, in the dimension of the bounds `Bounds`. A ray through an exact edge or corner of cells steps along x first, then y. The dimensions take it through `spatial2d::GridRay2D` and `spatial3d::GridRay3D`, which name each cell with the cell of their dimension.
template <typename Bounds> class GridRay final {
  public:
    using Geometry = Space<Bounds>;
    using Point = typename Geometry::Point;
    using Ray = typename Geometry::Ray;
    using Cell = std::array<int, Geometry::kAxes>;

    // Calls `visit(cell, distance, normal)` for every crossed cell in order, with the distance where the ray enters the cell and the normal of the side it enters through, which is zero for the cell of the origin. Visiting stops when `visit` returns `false` or the ray ends, so the ray needs a finite length within the 32-bit range of cells and the cells a positive size, or it throws `std::invalid_argument`.
    template <typename Visit> static void traverse(const Ray& ray, Point cellSize, Visit&& visit) {
        requireCastable(ray, cellSize);
        const auto origin = Geometry::toArray(ray.origin);
        const auto direction = Geometry::toArray(ray.direction);
        const auto size = Geometry::toArray(cellSize);
        Cell cell{};
        Cell step{};

        // The distances to the next boundaries add up in double precision, which keeps them growing across every cell of the 32-bit range where a float stops changing after about 2^24 steps.
        std::array<double, Geometry::kAxes> next{};
        std::array<double, Geometry::kAxes> delta{};
        for (std::size_t axis = 0; axis < Geometry::kAxes; ++axis) {
            cell[axis] = static_cast<int>(std::floor(origin[axis] / size[axis]));
            step[axis] = direction[axis] > 0.0F ? 1 : -1;
            next[axis] = boundary(origin[axis], direction[axis], size[axis], cell[axis]);
            delta[axis] = direction[axis] != 0.0F ? static_cast<double>(size[axis]) / std::fabs(static_cast<double>(direction[axis])) : kUnreachable;
        }

        if (!visit(cell, 0.0F, Point{})) {
            return;
        }

        for (;;) {
            std::size_t axis = 0;
            for (std::size_t other = 1; other < Geometry::kAxes; ++other) {
                if (next[other] < next[axis]) {
                    axis = other;
                }
            }

            const double distance = next[axis];
            cell[axis] += step[axis];
            next[axis] += delta[axis];
            std::array<float, Geometry::kAxes> normal{};
            normal[axis] = static_cast<float>(-step[axis]);
            if (distance > static_cast<double>(ray.length) || !visit(cell, static_cast<float>(distance), Geometry::toPoint(normal))) {
                return;
            }
        }
    }

    static void requireCellSize(Point cellSize) {
        for (const float size : Geometry::toArray(cellSize)) {
            if (!(size > 0.0F) || !std::isfinite(size)) {
                throw std::invalid_argument("Grid cells need a positive and finite size.");
            }
        }
    }

  private:
    static constexpr double kUnreachable = std::numeric_limits<double>::infinity();

    // Cells stay below this magnitude, so stepping past the last cell never overflows.
    static constexpr float kCellLimit = 2147483648.0F;

    static void requireCastable(const Ray& ray, Point cellSize) {
        requireCellSize(cellSize);
        if (!std::isfinite(ray.length) || !ray.origin.isFinite() || !ray.direction.isFinite()) {
            throw std::invalid_argument("A ray across an unbounded grid needs a finite origin, direction and length.");
        }

        const auto size = Geometry::toArray(cellSize);
        const auto origin = Geometry::toArray(ray.origin);
        const auto end = Geometry::toArray(ray.getEndPoint());
        for (std::size_t axis = 0; axis < Geometry::kAxes; ++axis) {
            if (!(std::fabs(origin[axis] / size[axis]) < kCellLimit) || !(std::fabs(end[axis] / size[axis]) < kCellLimit)) {
                throw std::invalid_argument("A grid ray must stay within the 32-bit range of cells.");
            }
        }
    }

    [[nodiscard]] static double boundary(float origin, float direction, float size, int cell) noexcept {
        if (direction > 0.0F) {
            return ((static_cast<double>(cell) + 1.0) * size - origin) / direction;
        }

        if (direction < 0.0F) {
            return (static_cast<double>(cell) * size - origin) / direction;
        }

        return kUnreachable;
    }
};

} // namespace haylen::spatial
