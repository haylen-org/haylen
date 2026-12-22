#pragma once

#include <cstddef>

#include "haylen/math/Rect2D.hpp"
#include "haylen/math/Vec2.hpp"

namespace haylen::navigation2d::delaunay {

// The square tiles of a navigation mesh of 2D over its bounds, row by row from the smallest corner. Neighboring tiles compute their shared border from the same numbers, so it is the same float in both.
struct TileGrid2D {
    // A range of columns and rows, empty when the largest is below the smallest.
    struct Range {
        int minX = 0;
        int minY = 0;
        int maxX = -1;
        int maxY = -1;
    };

    math::Rect2D bounds;
    float tileSize = 1.0F;
    int columns = 0;
    int rows = 0;

    // Throws `std::invalid_argument` for bounds that need more tiles than a mesh holds.
    [[nodiscard]] static TileGrid2D make(const math::Rect2D& bounds, float tileSize);

    [[nodiscard]] std::size_t getTileCount() const noexcept {
        return static_cast<std::size_t>(columns) * static_cast<std::size_t>(rows);
    }
    // The corners of a tile, which a rectangle of a position and a size would round differently from its neighbor.
    [[nodiscard]] math::Vec2 getTileMin(std::size_t tile) const noexcept;
    [[nodiscard]] math::Vec2 getTileMax(std::size_t tile) const noexcept;

    // The tiles that an area reaches, borders included.
    [[nodiscard]] Range getRange(const math::Rect2D& area) const noexcept;
};

} // namespace haylen::navigation2d::delaunay
