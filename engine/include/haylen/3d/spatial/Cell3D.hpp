#pragma once

namespace haylen::spatial3d {

// A cell of a grid of boxes, addressed by its column, row and layer along `x`, `y` and `z`, which counts from the cell at the world origin.
struct Cell3D {
    // The farthest that the grids of the engine keep a cell from the first one along each axis.
    static constexpr int kMaxCoordinate = 1 << 20;

    int x = 0;
    int y = 0;
    int z = 0;

    [[nodiscard]] bool operator==(const Cell3D&) const noexcept = default;
};

} // namespace haylen::spatial3d
