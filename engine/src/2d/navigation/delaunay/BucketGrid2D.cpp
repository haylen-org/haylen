#include "2d/navigation/delaunay/BucketGrid2D.hpp"

#include <algorithm>
#include <cmath>
#include <span>

namespace haylen::navigation2d::delaunay {

void BucketGrid2D::clear() noexcept {
    columns = 0;
    rows = 0;
    starts.clear();
    items.clear();
}

int BucketGrid2D::clampColumn(float x) const noexcept {
    return static_cast<int>(std::clamp(std::floor((x - origin.x) / cellSize), 0.0F, static_cast<float>(columns - 1)));
}

int BucketGrid2D::clampRow(float y) const noexcept {
    return static_cast<int>(std::clamp(std::floor((y - origin.y) / cellSize), 0.0F, static_cast<float>(rows - 1)));
}

BucketGrid2D::Range BucketGrid2D::getRange(const math::Rect2D& area) const noexcept {
    const math::Vec2 min = area.getMin();
    const math::Vec2 max = area.getMax();
    const math::Vec2 end = origin + math::Vec2{static_cast<float>(columns), static_cast<float>(rows)} * cellSize;
    if (columns == 0 || !(max.x >= origin.x) || !(max.y >= origin.y) || !(min.x <= end.x) || !(min.y <= end.y)) {
        return {};
    }

    return {.minX = clampColumn(min.x), .minY = clampRow(min.y), .maxX = clampColumn(max.x), .maxY = clampRow(max.y)};
}

void BucketGrid2D::build(std::span<const math::Rect2D> boxes, const math::Rect2D& area) {
    clear();
    origin = area.getMin();

    // Cells about as wide as the items keep each list short, within a bounded number of cells.
    const float extent = std::max({area.width, area.height, 1.0e-3F});
    const float side = std::sqrt(std::max(area.width * area.height, 1.0e-6F) / static_cast<float>(std::max<std::size_t>(boxes.size(), 1)));
    cellSize = std::max(side * 2.0F, extent / static_cast<float>(kMaxCells));
    columns = std::clamp(static_cast<int>(std::ceil(area.width / cellSize)), 1, kMaxCells);
    rows = std::clamp(static_cast<int>(std::ceil(area.height / cellSize)), 1, kMaxCells);

    std::vector<std::uint32_t> counts(static_cast<std::size_t>(columns) * static_cast<std::size_t>(rows) + 1, 0);
    for (const math::Rect2D& box : boxes) {
        const Range range = getRange(box);
        for (int y = range.minY; y <= range.maxY; ++y) {
            for (int x = range.minX; x <= range.maxX; ++x) {
                ++counts[static_cast<std::size_t>(y * columns + x) + 1];
            }
        }
    }

    for (std::size_t cell = 1; cell < counts.size(); ++cell) {
        counts[cell] += counts[cell - 1];
    }

    starts = counts;
    items.resize(counts.back());
    for (std::size_t item = 0; item < boxes.size(); ++item) {
        const Range range = getRange(boxes[item]);
        for (int y = range.minY; y <= range.maxY; ++y) {
            for (int x = range.minX; x <= range.maxX; ++x) {
                items[counts[static_cast<std::size_t>(y * columns + x)]++] = static_cast<std::uint32_t>(item);
            }
        }
    }
}

std::span<const std::uint32_t> BucketGrid2D::at(math::Vec2 point) const noexcept {
    const Range range = getRange({point.x, point.y, 0.0F, 0.0F});
    if (range.maxX < range.minX) {
        return {};
    }

    const auto cell = static_cast<std::size_t>(range.minY * columns + range.minX);
    return std::span<const std::uint32_t>(items).subspan(starts[cell], starts[cell + 1] - starts[cell]);
}

void BucketGrid2D::collect(const math::Rect2D& area, std::vector<std::uint32_t>& found) const {
    found.clear();
    const Range range = getRange(area);
    for (int y = range.minY; y <= range.maxY; ++y) {
        for (int x = range.minX; x <= range.maxX; ++x) {
            const auto cell = static_cast<std::size_t>(y * columns + x);
            const auto held = std::span(items).subspan(starts[cell], starts[cell + 1] - starts[cell]);
            found.insert(found.end(), held.begin(), held.end());
        }
    }

    std::ranges::sort(found);
    found.erase(std::ranges::unique(found).begin(), found.end());
}

} // namespace haylen::navigation2d::delaunay
