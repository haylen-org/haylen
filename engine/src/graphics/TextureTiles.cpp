#include "graphics/TextureTiles.hpp"

#include <algorithm>
#include <bit>
#include <cmath>

namespace haylen::graphics {

TextureTiles::TextureTiles(const gpu::Device::TileLayout& tiles, int width, int height) : tileSize{tiles.tileWidth, tiles.tileHeight} {
    std::size_t count = 0;
    for (int index = 0; index < tiles.tailLevel; ++index) {
        Level& level = levels.emplace_back(Level{.size = {std::max(width >> index, 1), std::max(height >> index, 1)}, .first = count});
        level.tiles = {(level.size[0] + tileSize[0] - 1) / tileSize[0], (level.size[1] + tileSize[1] - 1) / tileSize[1]};
        count += static_cast<std::size_t>(level.tiles[0]) * static_cast<std::size_t>(level.tiles[1]);
    }

    grid.width = static_cast<float>(width * kTileCells) / static_cast<float>(tileSize[0]);
    grid.height = static_cast<float>(height * kTileCells) / static_cast<float>(tileSize[1]);
    grid.columns = static_cast<int>(std::ceil(grid.width));
    grid.rows = static_cast<int>(std::ceil(grid.height));
    cells = {grid.columns, grid.rows};
    held.resize(count);
    seen.resize(count);
    asked = std::vector<std::atomic<std::uint64_t>>((count + 63) / 64);
    table.resize((static_cast<std::size_t>(grid.columns) * static_cast<std::size_t>(grid.rows) + kWordCells - 1) / kWordCells);
    clear();
}

void TextureTiles::ask(const math::Rect2D& region, float pixels) noexcept {
    askedAny.store(true, std::memory_order_relaxed);
    const auto side = static_cast<float>(std::max(levels.front().size[0], levels.front().size[1]));
    const float finest = std::log2(std::max(side / pixels, 1.0F));
    if (!(finest < static_cast<float>(levels.size())) || !std::isfinite(region.x + region.y + region.width + region.height)) {
        return;
    }

    const Run touchedColumns = findTouched(region.x, region.width, grid.width, grid.columns);
    const Run touchedRows = findTouched(region.y, region.height, grid.height, grid.rows);
    for (auto index = static_cast<std::size_t>(finest); index < levels.size(); ++index) {
        const Level& level = levels[index];
        const Run columns = findTiles(level, 0, touchedColumns);
        const Run rows = findTiles(level, 1, touchedRows);
        for (int row = 0; row < rows.count; ++row) {
            for (int column = 0; column < columns.count; ++column) {
                const int place = (rows.first + row) % level.tiles[1] * level.tiles[0] + (columns.first + column) % level.tiles[0];
                const std::size_t tile = level.first + static_cast<std::size_t>(place);
                asked[tile / 64].fetch_or(std::uint64_t{1} << (tile % 64), std::memory_order_relaxed);
            }
        }
    }
}

TextureTiles::Run TextureTiles::findTouched(float from, float length, float covered, int count) noexcept {
    if (length >= 1.0F) {
        return {.count = count};
    }

    const float start = from - std::floor(from);
    const float end = start + std::max(length, 0.0F);
    const int last = end < 1.0F ? static_cast<int>(end * covered) : count + static_cast<int>((end - 1.0F) * covered);
    return wrap(static_cast<int>(start * covered), last, count);
}

bool TextureTiles::takeAsks(std::uint64_t frame) noexcept {
    if (!askedAny.exchange(false, std::memory_order_relaxed)) {
        return false;
    }

    for (std::size_t word = 0; word < asked.size(); ++word) {
        std::uint64_t bits = asked[word].exchange(0, std::memory_order_relaxed);
        for (; bits != 0; bits &= bits - 1) {
            seen[word * 64 + static_cast<std::size_t>(std::countr_zero(bits))] = frame;
        }
    }

    return true;
}

TextureTiles::Tile TextureTiles::getTile(std::size_t index) const noexcept {
    const auto after = std::ranges::upper_bound(levels, index, {}, &Level::first);
    const Level& level = *std::prev(after);
    const int place = static_cast<int>(index - level.first);
    return {.level = static_cast<int>(std::prev(after) - levels.begin()), .column = place % level.tiles[0], .row = place / level.tiles[0]};
}

void TextureTiles::setHeld(std::size_t index, bool value) {
    held[index] = value;
    const Tile tile = getTile(index);
    const Level& level = levels[static_cast<std::size_t>(tile.level)];
    const Run columns = findCells(level, 0, tile.column);
    const Run rows = findCells(level, 1, tile.row);
    for (int row = 0; row < rows.count; ++row) {
        for (int column = 0; column < columns.count; ++column) {
            const int x = (columns.first + column) % cells[0];
            const int y = (rows.first + row) % cells[1];
            const auto cell = static_cast<std::size_t>(y * cells[0] + x);
            const auto shift = static_cast<std::uint32_t>(cell % kWordCells * 4);
            std::uint32_t& word = table[cell / kWordCells];
            word = (word & ~(0xFU << shift)) | (static_cast<std::uint32_t>(findFinest(x, y)) << shift);
        }
    }
}

// Every cell names the tail, which a texture always holds.
void TextureTiles::clear() noexcept {
    held.assign(held.size(), false);
    std::ranges::fill(table, static_cast<std::uint32_t>(levels.size()) * 0x11111111U);
}

int TextureTiles::findFinest(int column, int row) const noexcept {
    auto level = static_cast<int>(levels.size());
    while (level > 0 && holdsAround(levels[static_cast<std::size_t>(level - 1)], column, row)) {
        --level;
    }

    return level;
}

bool TextureTiles::holdsAround(const Level& level, int column, int row) const noexcept {
    const Run columns = findTiles(level, 0, {.first = column, .count = 1});
    const Run rows = findTiles(level, 1, {.first = row, .count = 1});
    for (int y = 0; y < rows.count; ++y) {
        for (int x = 0; x < columns.count; ++x) {
            const int place = (rows.first + y) % level.tiles[1] * level.tiles[0] + (columns.first + x) % level.tiles[0];
            if (!held[level.first + static_cast<std::size_t>(place)]) {
                return false;
            }
        }
    }

    return true;
}

// A cell is a fourth of a tile of the largest level, whose sides are those of every level, so its place on a smaller level follows from the share of the texture that it covers.
TextureTiles::Run TextureTiles::findTiles(const Level& level, int side, Run touched) const noexcept {
    const auto axis = static_cast<std::size_t>(side);
    if (touched.count >= cells[axis]) {
        return {.count = level.tiles[axis]};
    }

    const auto size = static_cast<float>(level.size[axis]);
    const float cell = size / (axis == 0 ? grid.width : grid.height);
    const float start = static_cast<float>(touched.first) * cell - kMargin;
    const int last = touched.first + touched.count;
    const float end = (last < cells[axis] ? static_cast<float>(last) * cell : size + static_cast<float>(last - cells[axis]) * cell) + kMargin;
    if (end - start >= size) {
        return {.count = level.tiles[axis]};
    }

    // The last tile of a level is cut by its edge, so a place past the edge counts from the first tile again.
    const auto tile = static_cast<float>(tileSize[axis]);
    const int first = start < 0.0F ? static_cast<int>((start + size) / tile) - level.tiles[axis] : static_cast<int>(start / tile);
    const int beyond = end >= size ? static_cast<int>((end - size) / tile) + level.tiles[axis] : static_cast<int>(end / tile);
    return wrap(first, beyond, level.tiles[axis]);
}

TextureTiles::Run TextureTiles::findCells(const Level& level, int side, int tile) const noexcept {
    const auto axis = static_cast<std::size_t>(side);
    const float cell = static_cast<float>(level.size[axis]) / (axis == 0 ? grid.width : grid.height);
    const float start = (static_cast<float>(tile * tileSize[axis]) - kMargin) / cell;
    const float end = (static_cast<float>(std::min((tile + 1) * tileSize[axis], level.size[axis])) + kMargin) / cell;
    return wrap(static_cast<int>(std::floor(start)) - 1, static_cast<int>(end) + 1, cells[axis]);
}

TextureTiles::Run TextureTiles::wrap(int first, int last, int count) noexcept {
    if (last - first + 1 >= count) {
        return {.count = count};
    }

    return {.first = (first % count + count) % count, .count = last - first + 1};
}

} // namespace haylen::graphics
