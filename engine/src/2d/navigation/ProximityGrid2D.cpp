#include "2d/navigation/ProximityGrid2D.hpp"

#include <algorithm>
#include <cmath>

namespace haylen::navigation2d {

void ProximityGrid2D::clear() noexcept {
    added.clear();
}

void ProximityGrid2D::add(math::Vec2 position, std::uint32_t id) {
    added.push_back({.position = position, .id = id});
}

int ProximityGrid2D::clampColumn(float x) const noexcept {
    return std::clamp(static_cast<int>(std::floor((x - origin.x) / side)), 0, columns - 1);
}

int ProximityGrid2D::clampRow(float y) const noexcept {
    return std::clamp(static_cast<int>(std::floor((y - origin.y) / side)), 0, rows - 1);
}

std::size_t ProximityGrid2D::cellOf(math::Vec2 point) const noexcept {
    return static_cast<std::size_t>(clampRow(point.y)) * static_cast<std::size_t>(columns) + static_cast<std::size_t>(clampColumn(point.x));
}

void ProximityGrid2D::build(float cellSize) {
    items.resize(added.size());
    if (added.empty()) {
        columns = 0;
        rows = 0;
        return;
    }

    math::Vec2 low = added.front().position;
    math::Vec2 high = low;
    for (const Item& item : added) {
        low = math::Vec2::min(low, item.position);
        high = math::Vec2::max(high, item.position);
    }

    // The cells are as wide as the caller asks, and grow further when the points spread over a huge area.
    origin = low;
    side = cellSize > 0.0F ? cellSize : 1.0F;
    const auto limit = static_cast<float>(added.size() * 4 + 16);
    while (std::floor((high.x - low.x) / side + 1.0F) * std::floor((high.y - low.y) / side + 1.0F) > limit) {
        side *= 2.0F;
    }

    columns = static_cast<int>((high.x - low.x) / side) + 1;
    rows = static_cast<int>((high.y - low.y) / side) + 1;

    // A counting sort lays the points of each cell side by side. The buffers hold the most cells that this many points take, so points that move allocate nothing.
    const std::size_t cellCount = static_cast<std::size_t>(columns) * static_cast<std::size_t>(rows);
    starts.reserve(static_cast<std::size_t>(limit) + 1);
    fill.reserve(static_cast<std::size_t>(limit));
    starts.assign(cellCount + 1, 0);
    for (const Item& item : added) {
        ++starts[cellOf(item.position) + 1];
    }

    for (std::size_t cell = 0; cell < cellCount; ++cell) {
        starts[cell + 1] += starts[cell];
    }

    fill.assign(starts.begin(), starts.end() - 1);
    for (const Item& item : added) {
        items[fill[cellOf(item.position)]++] = item;
    }
}

void ProximityGrid2D::findNearest(math::Vec2 point, float range, std::size_t count, std::uint32_t self, std::vector<Neighbor>& neighbors) const {
    neighbors.clear();
    if (count == 0 || !(range > 0.0F) || items.empty()) {
        return;
    }

    const int left = clampColumn(point.x - range);
    const int right = clampColumn(point.x + range);
    const int top = clampRow(point.y - range);
    const int bottom = clampRow(point.y + range);
    for (int row = top; row <= bottom; ++row) {
        for (int column = left; column <= right; ++column) {
            const std::size_t cell = static_cast<std::size_t>(row) * static_cast<std::size_t>(columns) + static_cast<std::size_t>(column);
            for (std::uint32_t slot = starts[cell]; slot < starts[cell + 1]; ++slot) {
                const Item& item = items[slot];
                const float distanceSquared = math::Vec2::distanceSquared(point, item.position);
                if (item.id == self || distanceSquared >= range * range) {
                    continue;
                }

                const Neighbor candidate{distanceSquared, item.id};
                if (neighbors.size() == count) {
                    if (!(candidate < neighbors.back())) {
                        continue;
                    }

                    neighbors.pop_back();
                }

                neighbors.insert(std::ranges::upper_bound(neighbors, candidate), candidate);
            }
        }
    }
}

} // namespace haylen::navigation2d
