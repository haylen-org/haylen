#pragma once

#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

#include "haylen/math/Rect2D.hpp"
#include "haylen/math/Vec2.hpp"

namespace haylen::navigation2d::delaunay {

// A uniform grid of cells over an area that lists the items whose bounds reach each cell, in one array, such as the triangles and walls of a navigation mesh. It is built once and read by queries that allocate nothing once their buffers have grown.
class BucketGrid2D final {
  public:
    // The most cells along one side.
    static constexpr int kMaxCells = 1024;

    void build(std::span<const math::Rect2D> boxes, const math::Rect2D& area);
    void clear() noexcept;

    // The items whose bounds reach the cell of the point, or none for a point outside the grid.
    [[nodiscard]] std::span<const std::uint32_t> at(math::Vec2 point) const noexcept;

    // Fills the list with every item whose cell reaches the area, once each, in increasing order.
    void collect(const math::Rect2D& area, std::vector<std::uint32_t>& found) const;

  private:
    struct Range {
        int minX = 0;
        int minY = 0;
        int maxX = -1;
        int maxY = -1;
    };

    [[nodiscard]] Range getRange(const math::Rect2D& area) const noexcept;
    [[nodiscard]] int clampColumn(float x) const noexcept;
    [[nodiscard]] int clampRow(float y) const noexcept;

    math::Vec2 origin;
    float cellSize = 1.0F;
    int columns = 0;
    int rows = 0;
    std::vector<std::uint32_t> starts;
    std::vector<std::uint32_t> items;
};

} // namespace haylen::navigation2d::delaunay
