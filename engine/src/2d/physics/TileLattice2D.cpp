#include "2d/physics/TileLattice2D.hpp"

#include <algorithm>
#include <cmath>

namespace haylen::physics2d {

TileLattice2D::TileLattice2D(const tiled::Map2D& map, math::Vec2 origin) : orientation(map.orientation), start(origin), tile(map.tileSize), block(map.tileSize * (map.orientation == tiled::Map2D::Orientation::Orthogonal ? kStraightTiles : kTurnedTiles)), staggerX(map.staggerAxis == spatial2d::Stagger2D::Axis::X), staggerEven(map.staggerIndex == spatial2d::Stagger2D::Index::Even) {
    switch (orientation) {
    case tiled::Map2D::Orientation::Orthogonal:
    case tiled::Map2D::Orientation::Oblique:
        base = map.cellToWorld(0, 0);
        across = map.cellToWorld(1, 0) - base;
        down = map.cellToWorld(0, 1) - base;
        break;
    case tiled::Map2D::Orientation::Isometric:
        base = map.cellToWorld(0, 0);
        across = tile * 0.5F;
        down = {-across.x, across.y};
        break;
    case tiled::Map2D::Orientation::Staggered:
        base = {staggerEven ? 0.0F : tile.x * -0.5F, 0.0F};
        across = tile * 0.5F;
        down = {-across.x, across.y};
        break;
    case tiled::Map2D::Orientation::Hexagonal: {
        const float size = staggerX ? tile.x : tile.y;
        const auto side = static_cast<float>(map.hexSideLength);
        line = (size + side) * 0.5F;
        tip = (size - side) * 0.5F;
        break;
    }
    }
}

bool TileLattice2D::isOdd(int value) noexcept {
    return value % 2 != 0;
}

bool TileLattice2D::isShifted(int value) const noexcept {
    return isOdd(value) != staggerEven;
}

TileLattice2D::Outline TileLattice2D::getOutline(int column, int row) const noexcept {
    if (orientation == tiled::Map2D::Orientation::Hexagonal) {
        const int shift = isShifted(staggerX ? column : row) ? 1 : 0;
        const int x = column * 2 + (staggerX ? 0 : shift);
        const int y = row * 2 + (staggerX ? shift : 0);
        if (staggerX) {
            return {.corners = {{{x + 1, y}, {x + 2, y}, {x + 3, y + 1}, {x + 2, y + 2}, {x + 1, y + 2}, {x, y + 1}}}, .count = 6};
        }

        return {.corners = {{{x + 1, y}, {x + 2, y + 1}, {x + 2, y + 2}, {x + 1, y + 3}, {x, y + 2}, {x, y + 1}}}, .count = 6};
    }

    int x = column;
    int y = row;
    if (orientation == tiled::Map2D::Orientation::Staggered) {
        // The top corner of a diamond lies half tiles right of the grid and below it, which sum up to an even number once the grid starts half a tile further left for an odd stagger.
        const int shift = isShifted(staggerX ? column : row) ? 1 : 0;
        const int right = (staggerX ? column : column * 2 + shift) + (staggerEven ? 1 : 2);
        const int below = staggerX ? row * 2 + shift : row;
        x = (below + right) / 2;
        y = (below - right) / 2;
    }

    // A skew that passes the diagonal turns the cells over.
    if (math::Vec2::cross(across, down) < 0.0F) {
        return {.corners = {{{x, y}, {x, y + 1}, {x + 1, y + 1}, {x + 1, y}}}, .count = 4};
    }

    return {.corners = {{{x, y}, {x + 1, y}, {x + 1, y + 1}, {x, y + 1}}}, .count = 4};
}

math::Vec2 TileLattice2D::place(Corner corner) const noexcept {
    if (orientation != tiled::Map2D::Orientation::Hexagonal) {
        return start + base + across * static_cast<float>(corner.x) + down * static_cast<float>(corner.y);
    }

    // The lines of hexagons run along one axis, whose corners come in pairs, one at the tip and one at the side.
    const int along = staggerX ? corner.x : corner.y;
    const int other = staggerX ? corner.y : corner.x;
    const int pair = along >= 0 ? along / 2 : (along - 1) / 2;
    const float far = static_cast<float>(pair) * line + (isOdd(along) ? tip : 0.0F);
    const float half = static_cast<float>(other) * (staggerX ? tile.y : tile.x) * 0.5F;
    return start + (staggerX ? math::Vec2{far, half} : math::Vec2{half, far});
}

math::Rect2D TileLattice2D::getBounds(int column, int row) const noexcept {
    const Outline outline = getOutline(column, row);
    math::Vec2 low = place(outline.corners.front());
    math::Vec2 high = low;
    for (const Corner corner : outline.get()) {
        const math::Vec2 point = place(corner);
        low = math::Vec2::min(low, point);
        high = math::Vec2::max(high, point);
    }

    return math::Rect2D::fromMinMax(low, high);
}

tiled::Map2D::CellArea TileLattice2D::findCells(const math::Rect2D& area) const noexcept {
    const math::Rect2D near = area.translated(-start);
    if (orientation == tiled::Map2D::Orientation::Staggered || orientation == tiled::Map2D::Orientation::Hexagonal) {
        // Lines of cells overlap, so one that starts a tile before the area may reach into it.
        const float step = orientation == tiled::Map2D::Orientation::Hexagonal ? line : (staggerX ? tile.x : tile.y) * 0.5F;
        const math::Vec2 size = staggerX ? math::Vec2{step, tile.y} : math::Vec2{tile.x, step};
        const math::Vec2 first = near.getMin() / size;
        const math::Vec2 last = near.getMax() / size;
        return {.left = static_cast<int>(std::floor(first.x)) - 2, .top = static_cast<int>(std::floor(first.y)) - 2, .right = static_cast<int>(std::ceil(last.x)) + 1, .bottom = static_cast<int>(std::ceil(last.y)) + 1};
    }

    // The way of each corner of the area along the sides of a cell, by the inverse of the two steps.
    const float determinant = math::Vec2::cross(across, down);
    const std::array<math::Vec2, 4> corners{near.getMin(), {near.getRight(), near.getTop()}, near.getMax(), {near.getLeft(), near.getBottom()}};
    math::Vec2 low{};
    math::Vec2 high{};
    for (std::size_t index = 0; index < corners.size(); ++index) {
        const math::Vec2 way = corners[index] - base;
        const math::Vec2 cell{math::Vec2::cross(way, down) / determinant, math::Vec2::cross(across, way) / determinant};
        low = index == 0 ? cell : math::Vec2::min(low, cell);
        high = index == 0 ? cell : math::Vec2::max(high, cell);
    }

    return {.left = static_cast<int>(std::floor(low.x)), .top = static_cast<int>(std::floor(low.y)), .right = static_cast<int>(std::ceil(high.x)) + 1, .bottom = static_cast<int>(std::ceil(high.y)) + 1};
}

bool TileLattice2D::isWhole(int column, int row, std::span<const math::Vec2> points) const noexcept {
    const Outline outline = getOutline(column, row);
    if (points.size() != outline.count) {
        return false;
    }

    const float most = std::min(tile.x, tile.y) * kTolerance;
    return std::ranges::all_of(outline.get(), [&](Corner corner) { return std::ranges::any_of(points, [&](math::Vec2 point) { return math::Vec2::distance(point, place(corner)) <= most; }); });
}

} // namespace haylen::physics2d
