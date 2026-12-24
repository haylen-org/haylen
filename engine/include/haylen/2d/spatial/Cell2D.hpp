#pragma once

namespace haylen::spatial2d {

// A grid cell addressed by column and row, counting from zero like Tiled cells.
struct Cell2D {
    int x = 0;
    int y = 0;

    [[nodiscard]] bool operator==(const Cell2D&) const noexcept = default;
};

} // namespace haylen::spatial2d
