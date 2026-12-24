#include "2d/navigation/delaunay/TileGrid2D.hpp"

#include <algorithm>
#include <cmath>
#include <stdexcept>

#include "haylen/2d/navigation/NavMeshSettings2D.hpp"

namespace haylen::navigation2d::delaunay {

TileGrid2D TileGrid2D::make(const math::Rect2D& bounds, float tileSize) {
    const double columns = std::max(1.0, std::ceil(static_cast<double>(bounds.width) / tileSize));
    const double rows = std::max(1.0, std::ceil(static_cast<double>(bounds.height) / tileSize));
    if (columns * rows > static_cast<double>(NavMeshSettings2D::kMaxTiles)) {
        throw std::invalid_argument("A navigation mesh holds at most 65536 tiles. Build it with a larger \"tileSize\" or smaller \"bounds\".");
    }

    return {.bounds = bounds, .tileSize = tileSize, .columns = static_cast<int>(columns), .rows = static_cast<int>(rows)};
}

math::Vec2 TileGrid2D::getTileMin(std::size_t tile) const noexcept {
    const auto column = static_cast<float>(tile % static_cast<std::size_t>(columns));
    const auto row = static_cast<float>(tile / static_cast<std::size_t>(columns));
    const math::Vec2 origin = bounds.getMin();
    return {origin.x + column * tileSize, origin.y + row * tileSize};
}

math::Vec2 TileGrid2D::getTileMax(std::size_t tile) const noexcept {
    const auto column = static_cast<float>(tile % static_cast<std::size_t>(columns));
    const auto row = static_cast<float>(tile / static_cast<std::size_t>(columns));
    const math::Vec2 origin = bounds.getMin();
    return {origin.x + (column + 1.0F) * tileSize, origin.y + (row + 1.0F) * tileSize};
}

TileGrid2D::Range TileGrid2D::getRange(const math::Rect2D& area) const noexcept {
    const math::Vec2 origin = bounds.getMin();
    const math::Vec2 min = (area.getMin() - origin) / tileSize;
    const math::Vec2 max = (area.getMax() - origin) / tileSize;
    if (!(max.x >= 0.0F) || !(max.y >= 0.0F) || !(min.x <= static_cast<float>(columns)) || !(min.y <= static_cast<float>(rows))) {
        return {};
    }

    return {
        .minX = static_cast<int>(std::clamp(std::floor(min.x), 0.0F, static_cast<float>(columns - 1))),
        .minY = static_cast<int>(std::clamp(std::floor(min.y), 0.0F, static_cast<float>(rows - 1))),
        .maxX = static_cast<int>(std::clamp(std::floor(max.x), 0.0F, static_cast<float>(columns - 1))),
        .maxY = static_cast<int>(std::clamp(std::floor(max.y), 0.0F, static_cast<float>(rows - 1))),
    };
}

} // namespace haylen::navigation2d::delaunay
