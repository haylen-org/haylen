#include "haylen/2d/navigation/DijkstraMap2D.hpp"

#include <algorithm>
#include <cmath>
#include <limits>
#include <stdexcept>
#include <utility>

namespace haylen::navigation2d {

bool DijkstraMap2D::isWorse(const OpenNode& lhs, const OpenNode& rhs) noexcept {
    return lhs.value != rhs.value ? lhs.value > rhs.value : lhs.cell > rhs.cell;
}

const DijkstraMap2D::Options DijkstraMap2D::kDefaultOptions{};

void DijkstraMap2D::requireGrid(const NavGrid2D& grid) const {
    if (grid.getWidth() != width || grid.getHeight() != height) {
        throw std::invalid_argument("A Dijkstra map only works with a grid of the size it was computed on.");
    }
}

void DijkstraMap2D::requireValid(std::span<const Source> sources) {
    if (!std::ranges::all_of(sources, [](const Source& source) { return std::isfinite(source.value); })) {
        throw std::invalid_argument("A Dijkstra map source needs a finite value.");
    }
}

core::TaskHandle DijkstraMap2D::computeAsync(core::JobSystem& jobs, std::shared_ptr<const NavGrid2D> grid, std::vector<Source> sources, const Options& options, MapCallback callback, core::Lifetime owner) {
    requireValid(sources);

    // clang-format off
    return jobs.run([grid = std::move(grid), sources = std::move(sources), options] {
        DijkstraMap2D map;
        map.compute(*grid, sources, options);
        return map;
    }, std::move(callback), {.owner = std::move(owner)});
    // clang-format on
}

void DijkstraMap2D::compute(const NavGrid2D& grid, std::span<const Source> sources, const Options& options) {
    requireValid(sources);
    width = grid.getWidth();
    height = grid.getHeight();
    diagonal = options.diagonal;
    values.assign(grid.getCellCount(), std::numeric_limits<float>::infinity());
    for (const Source& source : sources) {
        if (grid.isWalkable(source.cell)) {
            float& value = values[grid.indexOf(source.cell)];
            value = std::min(value, source.value);
        }
    }

    walk(grid);
}

void DijkstraMap2D::flee(const NavGrid2D& grid, float coefficient) {
    requireGrid(grid);

    if (!(coefficient < 0.0F) || !std::isfinite(coefficient)) {
        throw std::invalid_argument("A flee map needs a finite negative coefficient.");
    }

    for (float& value : values) {
        if (std::isfinite(value)) {
            value *= coefficient;
        }
    }

    walk(grid);
}

void DijkstraMap2D::walk(const NavGrid2D& grid) {
    open.clear();
    for (std::size_t index = 0; index < values.size(); ++index) {
        if (std::isfinite(values[index])) {
            open.push_back({.value = values[index], .cell = static_cast<std::int32_t>(index)});
        }
    }

    std::ranges::make_heap(open, &DijkstraMap2D::isWorse);

    // Values only fall, so a popped node whose value changed since it was pushed is stale and skipped.
    while (!open.empty()) {
        std::ranges::pop_heap(open, &DijkstraMap2D::isWorse);
        const OpenNode current = open.back();
        open.pop_back();
        const auto index = static_cast<std::size_t>(current.cell);
        if (current.value != values[index]) {
            continue;
        }

        // Stepping from a neighbor into this cell costs the step length times the cost of this cell.
        const float entry = grid.getCostAt(index);
        // clang-format off
        grid.forEachStep(grid.cellAt(index), diagonal, [&](spatial2d::Cell2D neighbor, float length) {
            const std::size_t target = grid.indexOf(neighbor);
            const float value = current.value + length * entry;
            if (value < values[target]) {
                values[target] = value;
                open.push_back({.value = value, .cell = static_cast<std::int32_t>(target)});
                std::ranges::push_heap(open, &DijkstraMap2D::isWorse);
            }
        });
        // clang-format on
    }
}

float DijkstraMap2D::getValue(spatial2d::Cell2D cell) const {
    if (cell.x < 0 || cell.y < 0 || cell.x >= width || cell.y >= height) {
        throw std::out_of_range("The cell is outside the Dijkstra map.");
    }

    return values[static_cast<std::size_t>(cell.y) * static_cast<std::size_t>(width) + static_cast<std::size_t>(cell.x)];
}

std::optional<spatial2d::Cell2D> DijkstraMap2D::getNext(const NavGrid2D& grid, spatial2d::Cell2D cell) const {
    requireGrid(grid);

    if (!grid.isWalkable(cell) || !std::isfinite(values[grid.indexOf(cell)])) {
        return std::nullopt;
    }

    const float here = values[grid.indexOf(cell)];
    std::optional<spatial2d::Cell2D> best;
    float bestTotal = std::numeric_limits<float>::infinity();
    // clang-format off
    grid.forEachStep(cell, diagonal, [&](spatial2d::Cell2D neighbor, float length) {
        const std::size_t index = grid.indexOf(neighbor);
        const float total = values[index] + length * grid.getCostAt(index);
        if (values[index] < here && total < bestTotal) {
            bestTotal = total;
            best = neighbor;
        }
    });
    // clang-format on
    return best;
}

} // namespace haylen::navigation2d
