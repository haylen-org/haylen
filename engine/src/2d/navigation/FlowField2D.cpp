#include "haylen/2d/navigation/FlowField2D.hpp"

#include <stdexcept>
#include <utility>

namespace haylen::navigation2d {

void FlowField2D::compute(const NavGrid2D& grid, std::span<const NavGrid2D::Cell> goals, const Options& options) {
    sources.clear();
    for (const NavGrid2D::Cell goal : goals) {
        sources.push_back({.cell = goal});
    }

    distances.compute(grid, sources, options);

    next.assign(grid.getCellCount(), -1);
    for (std::size_t index = 0; index < next.size(); ++index) {
        if (const std::optional<NavGrid2D::Cell> step = distances.getNext(grid, grid.cellAt(index))) {
            next[index] = static_cast<std::int32_t>(grid.indexOf(*step));
        }
    }
}

core::TaskHandle FlowField2D::computeAsync(core::JobSystem& jobs, std::shared_ptr<const NavGrid2D> grid, std::vector<NavGrid2D::Cell> goals, const Options& options, FieldCallback callback, core::Lifetime owner) {
    // clang-format off
    return jobs.run([grid = std::move(grid), goals = std::move(goals), options] {
        FlowField2D field;
        field.compute(*grid, goals, options);
        return field;
    }, std::move(callback), {.owner = std::move(owner)});
    // clang-format on
}

std::size_t FlowField2D::indexOf(NavGrid2D::Cell cell) const {
    if (cell.x < 0 || cell.y < 0 || cell.x >= getWidth() || cell.y >= getHeight()) {
        throw std::out_of_range("The cell is outside the flow field.");
    }

    return static_cast<std::size_t>(cell.y) * static_cast<std::size_t>(getWidth()) + static_cast<std::size_t>(cell.x);
}

std::optional<NavGrid2D::Cell> FlowField2D::getNext(NavGrid2D::Cell cell) const {
    const std::int32_t step = next[indexOf(cell)];
    if (step < 0) {
        return std::nullopt;
    }

    return NavGrid2D::Cell{step % getWidth(), step / getWidth()};
}

math::Vec2 FlowField2D::getDirection(NavGrid2D::Cell cell) const {
    const std::optional<NavGrid2D::Cell> step = getNext(cell);
    if (!step) {
        return {};
    }

    return math::Vec2{static_cast<float>(step->x - cell.x), static_cast<float>(step->y - cell.y)}.getNormalized();
}

float FlowField2D::getDistance(NavGrid2D::Cell cell) const {
    return distances.getValues()[indexOf(cell)];
}

} // namespace haylen::navigation2d
