#pragma once

#include <array>
#include <cstddef>
#include <span>
#include <vector>

#include "haylen/2d/tiled/Map2D.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/math/Vec2.hpp"

namespace haylen::physics2d {

// The outlines of the cells of a map in the world, whose corners neighboring cells share by whole numbers, so the side between two solid cells drops out exactly. The cells of an orthogonal, an isometric, a staggered or an oblique map are the squares of one grid that lies straight, turned or skewed, and those of a hexagonal map have six corners each.
class TileLattice2D final {
  public:
    // A corner that the outlines of the cells around it share.
    struct Corner {
        int x = 0;
        int y = 0;

        friend bool operator==(const Corner&, const Corner&) = default;
    };

    // The corners of one cell, clockwise on screen.
    struct Outline {
        std::array<Corner, 6> corners{};
        std::size_t count = 0;

        // The view reads this outline, so an outline that nothing holds has none.
        [[nodiscard]] std::span<const Corner> get() const& noexcept {
            return {corners.data(), count};
        }
        std::span<const Corner> get() const&& = delete;
    };

    // A cell of the map by its column and its row, or the way from one cell to another.
    struct Cell {
        int column = 0;
        int row = 0;
    };

    // The cells of a map, whose grid starts at the origin.
    TileLattice2D(const tiled::Map2D& map, math::Vec2 origin);

    [[nodiscard]] math::Vec2 getOrigin() const noexcept {
        return start;
    }
    [[nodiscard]] math::Vec2 getTileSize() const noexcept {
        return tile;
    }

    // The rectangles of the world that hold the cells in groups of about a thousand or fewer, from the origin on.
    [[nodiscard]] math::Vec2 getBlockSize() const noexcept {
        return block;
    }

    [[nodiscard]] Outline getOutline(int column, int row) const noexcept;
    // The cells that share the sides of a cell, each at the place of the corner where its side starts in the outline of the cell.
    [[nodiscard]] std::span<const Cell> getBeside(int column, int row) const noexcept {
        return {beside[isShifted(staggerX ? column : row) ? 1U : 0U].data(), sides};
    }

    [[nodiscard]] math::Vec2 place(Corner corner) const noexcept;
    [[nodiscard]] math::Rect2D getBounds(int column, int row) const noexcept;

    // The cells that may reach into the area, with some around them in every orientation but the orthogonal one, and whether one of them does.
    [[nodiscard]] tiled::Map2D::CellArea findCells(const math::Rect2D& area) const noexcept;
    [[nodiscard]] bool isReached(int column, int row, const math::Rect2D& area) const noexcept {
        return orientation == tiled::Map2D::Orientation::Orthogonal || getBounds(column, row).intersects(area);
    }

    // Whether the points outline the whole cell, from any corner on and in either winding, up to a hundredth of a tile.
    [[nodiscard]] bool isWhole(int column, int row, std::span<const math::Vec2> points) const noexcept;

  private:
    // The tiles across a block. The cells of the other orientations take more work each and lie closer than a tile apart.
    static constexpr float kStraightTiles = 32.0F;
    static constexpr float kTurnedTiles = 16.0F;
    static constexpr float kTolerance = 0.01F;

    [[nodiscard]] static bool isOdd(int value) noexcept;

    // Whether a staggered or hexagonal map shifts the row, or the column for one that staggers those, by half a tile.
    [[nodiscard]] bool isShifted(int line) const noexcept;

    // The corner that every other corner of a cell is counted from.
    [[nodiscard]] Corner getCorner(int column, int row) const noexcept;
    void findBeside() noexcept;

    tiled::Map2D::Orientation orientation;
    math::Vec2 start{};
    math::Vec2 tile{};
    math::Vec2 block{};
    bool staggerX = false;
    bool staggerEven = false;

    // The place of corner zero from the origin and the steps along the two sides of a cell, for the orientations whose cells have four corners.
    math::Vec2 base{};
    math::Vec2 across{};
    math::Vec2 down{};

    // The bounds of a cell from the place of its corner, and the ways to the cells across its sides, first those of the cells that no stagger shifts.
    math::Rect2D bounds{};
    std::array<std::array<Cell, 6>, 2> beside{};
    std::size_t sides = 4;

    // The way between two lines of hexagons and that from the tip of one to its side.
    float line = 0.0F;
    float tip = 0.0F;
};

} // namespace haylen::physics2d
