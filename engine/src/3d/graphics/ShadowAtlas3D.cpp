#include "3d/graphics/ShadowAtlas3D.hpp"

#include <algorithm>
#include <bit>

namespace haylen::graphics3d {

ShadowAtlas3D::ShadowAtlas3D(int x, int y, int regionSide, int smallest) : originX(x), originY(y), side(regionSide), minSize(smallest), levels(std::countr_zero(static_cast<unsigned>(regionSide / smallest)) + 1), nodes(getFirst(levels), Node::Free) {}

// The nodes of each level follow those of the level above it, row by row, so a level of 4 to the power of its depth squares starts after the squares of every level above it.
std::size_t ShadowAtlas3D::getFirst(int level) noexcept {
    return ((std::size_t{1} << (2U * static_cast<unsigned>(level))) - 1U) / 3U;
}

int ShadowAtlas3D::getLevel(int size) const noexcept {
    return std::countr_zero(static_cast<unsigned>(side / size));
}

std::optional<math::Rect2D> ShadowAtlas3D::allocate(int size) {
    const int target = getLevel(size);
    if (size > side || size < minSize || target >= levels) {
        return std::nullopt;
    }

    for (const bool splits : {false, true}) {
        if (const std::optional<std::size_t> found = find(0, 0, 0, target, splits)) {
            const int columns = 1 << target;
            const auto place = static_cast<int>(*found - getFirst(target));
            return getPixels(target, place % columns, place / columns);
        }
    }

    return std::nullopt;
}

// A free square above the target splits into four free quarters only when the search may split, so the first search fills the squares that are already split.
std::optional<std::size_t> ShadowAtlas3D::find(int level, int column, int row, int target, bool splits) {
    const std::size_t node = getFirst(level) + static_cast<std::size_t>(row) * (std::size_t{1} << static_cast<unsigned>(level)) + static_cast<std::size_t>(column);
    if (level == target) {
        if (nodes[node] != Node::Free) {
            return std::nullopt;
        }

        nodes[node] = Node::Used;
        return node;
    }

    if (nodes[node] == Node::Used || (nodes[node] == Node::Free && !splits)) {
        return std::nullopt;
    }

    const Node before = nodes[node];
    nodes[node] = Node::Split;
    for (int quarter = 0; quarter < 4; ++quarter) {
        if (const std::optional<std::size_t> found = find(level + 1, column * 2 + quarter % 2, row * 2 + quarter / 2, target, splits)) {
            return found;
        }
    }

    nodes[node] = before;
    return std::nullopt;
}

// The tile turns free, and each square whose four quarters are all free turns free as a whole.
void ShadowAtlas3D::release(const math::Rect2D& pixels) {
    const int size = static_cast<int>(pixels.width);
    int level = getLevel(size);
    int column = (static_cast<int>(pixels.x) - originX) / size;
    int row = (static_cast<int>(pixels.y) - originY) / size;
    nodes[getFirst(level) + static_cast<std::size_t>(row) * (std::size_t{1} << static_cast<unsigned>(level)) + static_cast<std::size_t>(column)] = Node::Free;
    while (level > 0) {
        const int parentColumn = column / 2;
        const int parentRow = row / 2;
        const std::size_t first = getFirst(level);
        const std::size_t rowSize = std::size_t{1} << static_cast<unsigned>(level);
        bool free = true;
        for (int quarter = 0; quarter < 4; ++quarter) {
            const std::size_t child = first + static_cast<std::size_t>(parentRow * 2 + quarter / 2) * rowSize + static_cast<std::size_t>(parentColumn * 2 + quarter % 2);
            free = free && nodes[child] == Node::Free;
        }

        if (!free) {
            return;
        }

        --level;
        column = parentColumn;
        row = parentRow;
        nodes[getFirst(level) + static_cast<std::size_t>(row) * (std::size_t{1} << static_cast<unsigned>(level)) + static_cast<std::size_t>(column)] = Node::Free;
    }
}

void ShadowAtlas3D::clear() noexcept {
    std::ranges::fill(nodes, Node::Free);
}

math::Rect2D ShadowAtlas3D::getPixels(int level, int column, int row) const noexcept {
    const int size = side >> level;
    return {static_cast<float>(originX + column * size), static_cast<float>(originY + row * size), static_cast<float>(size), static_cast<float>(size)};
}

} // namespace haylen::graphics3d
