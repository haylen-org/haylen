#include "haylen/2d/spatial/GridRay2D.hpp"

#include <array>

#include "haylen/math/Raycast2D.hpp"
#include "haylen/math/Rect2D.hpp"

namespace haylen::spatial2d {

std::optional<GridRay2D::Hit> GridRay2D::cast(const math::Ray2D& ray, math::Vec2 cellSize, const CellGrid2D& grid) {
    spatial::GridRay<math::Rect2D>::requireCellSize(cellSize);
    const math::Rect2D area{0.0F, 0.0F, static_cast<float>(grid.getWidth()) * cellSize.x, static_cast<float>(grid.getHeight()) * cellSize.y};
    const std::optional<math::RayHit2D> entry = math::Raycast2D::rect(ray, area);
    const std::optional<std::array<float, 2>> travel = math::Raycast2D::clip(ray, area);
    if (!entry || !travel) {
        return std::nullopt;
    }

    // The ray only travels between the sides of the grid where it enters and leaves it.
    const math::Ray2D inside{entry->point, ray.direction, (*travel)[1] - (*travel)[0]};
    std::optional<Hit> hit = cast(inside, cellSize, [&grid](Cell2D cell) { return grid.contains(cell) && grid[cell] != 0; });
    if (!hit) {
        return std::nullopt;
    }

    hit->distance += entry->distance;
    if (hit->normal.isZero()) {
        hit->normal = entry->normal;
    }

    return hit;
}

} // namespace haylen::spatial2d
