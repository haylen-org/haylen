#pragma once

#include <algorithm>
#include <cstddef>

#include "haylen/3d/navigation/NavMeshSettings3D.hpp"
#include "haylen/math/Box3D.hpp"
#include "haylen/math/Vec3.hpp"

namespace haylen::navigation3d::recast {

// The columns of tiles that a navigation mesh covers on the ground, from the smallest corner of its bounds, with the voxels of each tile and the border of voxels that a tile bakes around itself so its edges meet the tiles next to it.
struct TileGrid3D {
    // The columns from `minX` and `minZ` to `maxX` and `maxZ`, both included.
    struct Range {
        int minX = 0;
        int minZ = 0;
        int maxX = -1;
        int maxZ = -1;
    };

    math::Box3D bounds;
    float tileWorld = 0.0F;
    int tileCells = 0;
    int borderCells = 0;
    int columns = 0;
    int rows = 0;

    static constexpr std::size_t kMaxColumns = std::size_t{1} << 16U;
    static constexpr float kMaxVoxels = 1.0e9F;

    // Throws `std::invalid_argument` for bounds that need more columns than a mesh holds.
    [[nodiscard]] static TileGrid3D make(const NavMeshSettings3D& settings, const math::Box3D& area);

    [[nodiscard]] std::size_t getColumnCount() const noexcept {
        return static_cast<std::size_t>(columns) * static_cast<std::size_t>(rows);
    }
    [[nodiscard]] std::size_t getIndex(int x, int z) const noexcept {
        return static_cast<std::size_t>(z) * static_cast<std::size_t>(columns) + static_cast<std::size_t>(x);
    }

    // The ground of a column with the height of the bounds of the mesh, without and with its border.
    [[nodiscard]] math::Box3D getColumnBounds(int x, int z) const noexcept;
    [[nodiscard]] math::Box3D getBakeBounds(int x, int z, float cellSize) const noexcept;

    // The ground that the columns cover, which passes the largest sides of the bounds up to the end of their last tiles, with the height of the bounds.
    [[nodiscard]] math::Box3D getGround() const noexcept;

    // The whole voxels in a size, which stop at `kMaxVoxels`, a number past the size of any tile, so a setting that means no limit stays a whole number.
    [[nodiscard]] static int toVoxels(float value) noexcept {
        return static_cast<int>(std::min(value, kMaxVoxels));
    }

    // The columns that a box touches on the ground, within the grid.
    [[nodiscard]] Range getRange(const math::Box3D& area) const noexcept;

  private:
    // The column or row of a coordinate, kept from one before the grid to one past it.
    [[nodiscard]] int getCell(float value, float origin, int count) const noexcept;
};

} // namespace haylen::navigation3d::recast
