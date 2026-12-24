#pragma once

#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

#include "haylen/3d/spatial/Cell3D.hpp"
#include "haylen/math/Mat4.hpp"
#include "haylen/math/Vec3.hpp"

namespace haylen::procedural3d {

// A box of cells that each hold a tile and how many quarter turns it makes around `y`, counterclockwise seen from above, such as the rooms and stairs of a building or the pieces of a city. `WaveFunctionCollapse3D` fills one, and an app paints one as its sample or as the cells that must stay.
class TileGrid3D final {
  public:
    // A cell without a tile holds the tile `kEmpty`.
    static constexpr std::int32_t kEmpty = -1;
    static constexpr int kTurns = 4;
    static constexpr std::size_t kMaxCells = std::size_t{1} << 22;

    struct Tile {
        std::int32_t tile = kEmpty;
        int turns = 0;

        [[nodiscard]] bool operator==(const Tile&) const noexcept = default;
    };

    // The sides of a cell in meters and the lowest corner of the cell `(0, 0, 0)`.
    struct Layout {
        math::Vec3 cellSize{1.0F, 1.0F, 1.0F};
        math::Vec3 origin{};
    };

    // Starts empty. Throws `std::invalid_argument` for a side below one cell or for more than `kMaxCells` cells.
    TileGrid3D(int columns, int rows, int layers);

    // The cells along `x`, `y` and `z`.
    [[nodiscard]] int getWidth() const noexcept {
        return width;
    }
    [[nodiscard]] int getHeight() const noexcept {
        return height;
    }
    [[nodiscard]] int getDepth() const noexcept {
        return depth;
    }

    [[nodiscard]] bool contains(const spatial3d::Cell3D& cell) const noexcept;

    // The tile of a cell, empty outside the grid.
    [[nodiscard]] Tile getTile(const spatial3d::Cell3D& cell) const noexcept;

    // Turns past a full turn or below zero wrap around. Throws `std::out_of_range` outside the grid and `std::invalid_argument` for a tile below `kEmpty`.
    void setTile(const spatial3d::Cell3D& cell, Tile tile);

    // Every tile, the cells along `x` next to each other, then the rows along `y` and then the layers along `z`.
    [[nodiscard]] std::span<const Tile> getTiles() const noexcept {
        return tiles;
    }

    // Where each copy of a tile stands: its model, whose base is centered on its own origin, on the middle of the floor of its cell, turned as the tile is. Throws `std::invalid_argument` for a layout that is not finite or a side of a cell that is not above zero.
    [[nodiscard]] std::vector<math::Mat4> getTransforms(std::int32_t tile, const Layout& layout) const;

  private:
    [[nodiscard]] std::size_t getIndex(const spatial3d::Cell3D& cell) const noexcept {
        return (static_cast<std::size_t>(cell.z) * static_cast<std::size_t>(height) + static_cast<std::size_t>(cell.y)) * static_cast<std::size_t>(width) + static_cast<std::size_t>(cell.x);
    }

    int width;
    int height;
    int depth;
    std::vector<Tile> tiles;
};

} // namespace haylen::procedural3d
