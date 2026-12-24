#pragma once

#include <array>

#include "haylen/3d/spatial/Cell3D.hpp"
#include "haylen/math/Box3D.hpp"
#include "haylen/math/Ray3D.hpp"
#include "haylen/math/Vec3.hpp"
#include "haylen/spatial/GridRay.hpp"

namespace haylen::spatial3d {

// Walks the cells that a ray crosses in a grid of equal boxes whose first cell starts at the world origin, through `spatial::GridRay`, such as the voxels of a block world. A ray through an exact edge or corner of cells steps along x first, then y.
class GridRay3D final {
  public:
    // Calls `visit(cell, distance, normal)` for every crossed cell in order, with the distance where the ray enters the cell and the normal of the face it enters through, which is zero for the cell of the origin. Visiting stops when `visit` returns `false` or the ray ends, so the ray needs a finite length within the 32-bit range of cells and the cells a positive size, or it throws `std::invalid_argument`.
    template <typename Visit> static void traverse(const math::Ray3D& ray, math::Vec3 cellSize, Visit&& visit) {
        // clang-format off
        spatial::GridRay<math::Box3D>::traverse(ray, cellSize, [&visit](const std::array<int, 3>& cell, float distance, math::Vec3 normal) {
            return visit(Cell3D{cell[0], cell[1], cell[2]}, distance, normal);
        });
        // clang-format on
    }
};

} // namespace haylen::spatial3d
