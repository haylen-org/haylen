#include "haylen/2d/spatial/CellGrid2D.hpp"

#include <algorithm>
#include <stdexcept>
#include <string>

namespace haylen::spatial2d {

CellGrid2D::CellGrid2D(int columns, int rows, std::int32_t value) : width(columns), height(rows) {
    if (columns <= 0 || rows <= 0 || static_cast<std::int64_t>(columns) * rows > kMaxCells) {
        throw std::invalid_argument("A cell grid needs a positive size of at most " + std::to_string(kMaxCells) + " cells.");
    }

    values.assign(static_cast<std::size_t>(columns) * static_cast<std::size_t>(rows), value);
}

void CellGrid2D::requireInside(Cell2D cell) const {
    if (!contains(cell)) {
        throw std::out_of_range("Cell " + std::to_string(cell.x) + "," + std::to_string(cell.y) + " is outside the cell grid.");
    }
}

std::int32_t CellGrid2D::get(Cell2D cell) const {
    requireInside(cell);
    return values[indexOf(cell)];
}

void CellGrid2D::set(Cell2D cell, std::int32_t value) {
    requireInside(cell);
    values[indexOf(cell)] = value;
}

void CellGrid2D::fill(std::int32_t value) noexcept {
    std::ranges::fill(values, value);
}

} // namespace haylen::spatial2d
