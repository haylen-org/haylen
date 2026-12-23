#include "3d/graphics/ProbeTiles3D.hpp"

#include <algorithm>
#include <bit>

namespace haylen::graphics3d {

ProbeTiles3D::ProbeTiles3D(int pageWidth, int pageHeight, int maxPages) noexcept : width(pageWidth), height(pageHeight), pages(maxPages) {}

std::optional<ProbeTiles3D::Tile> ProbeTiles3D::take(int side) {
    const int blocks = width / getBlockWidth(side);
    if (blocks == 0 || side > height) {
        return std::nullopt;
    }

    for (int page = 0; page < pages; ++page) {
        for (Shelf& shelf : shelves) {
            const int block = std::countr_one(shelf.taken);
            if (shelf.page == page && shelf.side == side && block < blocks) {
                shelf.taken |= std::uint64_t{1} << static_cast<unsigned>(block);
                return Tile{.page = page, .x = block * getBlockWidth(side), .y = shelf.y, .side = side};
            }
        }

        if (const std::optional<int> row = findRow(page, side)) {
            shelves.push_back({.page = page, .y = *row, .side = side, .taken = 1});
            return Tile{.page = page, .x = 0, .y = *row, .side = side};
        }
    }

    return std::nullopt;
}

void ProbeTiles3D::release(const Tile& tile) {
    const auto shelf = std::ranges::find_if(shelves, [&tile](const Shelf& held) { return held.page == tile.page && held.y == tile.y; });
    if (shelf == shelves.end()) {
        return;
    }

    shelf->taken &= ~(std::uint64_t{1} << static_cast<unsigned>(tile.x / getBlockWidth(tile.side)));
    if (shelf->taken == 0) {
        shelves.erase(shelf);
    }
}

int ProbeTiles3D::getPageCount() const noexcept {
    int count = 0;
    for (const Shelf& shelf : shelves) {
        count = std::max(count, shelf.page + 1);
    }

    return count;
}

int ProbeTiles3D::getLargestSide() const noexcept {
    return static_cast<int>(std::bit_floor(static_cast<unsigned>(std::min(height, width * 2 / 3))));
}

// A shelf starts at the top of its page or right under another one, so the rows under the shelves of the page are the only ones to try.
std::optional<int> ProbeTiles3D::findRow(int page, int side) const noexcept {
    // clang-format off
    const auto isFree = [&](int row) {
        return row + side <= height && std::ranges::none_of(shelves, [&](const Shelf& shelf) { return shelf.page == page && row < shelf.y + shelf.side && shelf.y < row + side; });
    };
    // clang-format on
    std::optional<int> found;
    if (isFree(0)) {
        return 0;
    }

    for (const Shelf& shelf : shelves) {
        const int row = shelf.y + shelf.side;
        if (shelf.page == page && isFree(row)) {
            found = std::min(found.value_or(row), row);
        }
    }

    return found;
}

} // namespace haylen::graphics3d
