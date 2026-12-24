#include "3d/graphics/ProbeTiles3D.hpp"

#include <algorithm>
#include <utility>

namespace haylen::graphics3d {

ProbeTiles3D::ProbeTiles3D(int pageWidth, int pageHeight, int maxPages) noexcept : width(pageWidth), height(pageHeight), pages(maxPages) {}

void ProbeTiles3D::beginFrame(std::uint64_t value) noexcept {
    for (const Shelf& shelf : shelves) {
        // clang-format off
        vacancies += static_cast<std::uint64_t>(std::ranges::count_if(shelf.slots, [&](const Slot& slot) { return isInUse(slot) && slot.usedFrame + 1 < value; }));
        // clang-format on
    }

    frame = value;
}

std::optional<ProbeTiles3D::Tile> ProbeTiles3D::take(int blockWidth, int blockHeight) {
    if (blockWidth > width || blockHeight > height) {
        return std::nullopt;
    }

    std::optional<Tile> tile = findRoom(blockWidth, blockHeight);
    while (!tile && evictOldest()) {
        tile = findRoom(blockWidth, blockHeight);
    }

    return tile;
}

std::optional<ProbeTiles3D::Tile> ProbeTiles3D::findRoom(int blockWidth, int blockHeight) {
    for (int page = 0; page < pages; ++page) {
        // clang-format off
        auto shelf = std::ranges::find_if(shelves, [&](const Shelf& held) {
            return held.page == page && held.width == blockWidth && held.height == blockHeight && std::ranges::find(held.slots, 0U, &Slot::id) != held.slots.end();
        });
        // clang-format on
        if (shelf == shelves.end()) {
            const std::optional<int> row = findRow(page, blockHeight);
            if (!row) {
                continue;
            }

            shelf = shelves.insert(shelves.end(), Shelf{.page = page, .y = *row, .width = blockWidth, .height = blockHeight, .slots = std::vector<Slot>(static_cast<std::size_t>(width / blockWidth))});
        }

        const auto slot = std::ranges::find(shelf->slots, 0U, &Slot::id);
        *slot = {.id = ++lastId, .usedFrame = frame};
        return Tile{.page = page, .x = static_cast<int>(slot - shelf->slots.begin()) * blockWidth, .y = shelf->y, .width = blockWidth, .height = blockHeight, .id = lastId};
    }

    return std::nullopt;
}

// The new place may take the room of the old one, so the block leaves before the search, and a search that finds nothing leaves no trace, not even among the vacancies.
std::optional<ProbeTiles3D::Tile> ProbeTiles3D::resize(const Tile& tile, int blockWidth, int blockHeight) {
    std::vector<Shelf> before = shelves;
    const std::uint64_t vacanciesBefore = vacancies;
    release(tile);
    const std::optional<Tile> resized = take(blockWidth, blockHeight);
    if (!resized) {
        shelves = std::move(before);
        vacancies = vacanciesBefore;
    }

    return resized;
}

bool ProbeTiles3D::use(const Tile& tile) noexcept {
    for (Shelf& shelf : shelves) {
        const auto slot = std::ranges::find(shelf.slots, tile.id, &Slot::id);
        if (slot != shelf.slots.end()) {
            slot->usedFrame = frame;
            return true;
        }
    }

    return false;
}

void ProbeTiles3D::release(const Tile& tile) {
    release(tile.id);
}

void ProbeTiles3D::release(std::uint32_t id) {
    for (auto shelf = shelves.begin(); shelf != shelves.end(); ++shelf) {
        const auto slot = std::ranges::find(shelf->slots, id, &Slot::id);
        if (slot == shelf->slots.end()) {
            continue;
        }

        vacancies += isInUse(*slot) ? 1U : 0U;
        *slot = {};
        if (std::ranges::all_of(shelf->slots, [](const Slot& held) { return held.id == 0; })) {
            shelves.erase(shelf);
        }

        return;
    }
}

bool ProbeTiles3D::evictOldest() {
    Slot oldest;
    for (const Shelf& shelf : shelves) {
        for (const Slot& slot : shelf.slots) {
            if (slot.id != 0 && !isInUse(slot) && (oldest.id == 0 || slot.usedFrame < oldest.usedFrame)) {
                oldest = slot;
            }
        }
    }

    if (oldest.id == 0) {
        return false;
    }

    release(oldest.id);
    return true;
}

int ProbeTiles3D::getPageCount() const noexcept {
    int count = 0;
    for (const Shelf& shelf : shelves) {
        count = std::max(count, shelf.page + 1);
    }

    return count;
}

// A shelf starts at the top of its page or right under another one, so the rows under the shelves of the page are the only ones to try.
std::optional<int> ProbeTiles3D::findRow(int page, int blockHeight) const noexcept {
    // clang-format off
    const auto isFree = [&](int row) {
        return row + blockHeight <= height && std::ranges::none_of(shelves, [&](const Shelf& shelf) { return shelf.page == page && row < shelf.y + shelf.height && shelf.y < row + blockHeight; });
    };
    // clang-format on
    if (isFree(0)) {
        return 0;
    }

    std::optional<int> found;
    for (const Shelf& shelf : shelves) {
        const int row = shelf.y + shelf.height;
        if (shelf.page == page && isFree(row)) {
            found = std::min(found.value_or(row), row);
        }
    }

    return found;
}

} // namespace haylen::graphics3d
