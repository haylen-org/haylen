#pragma once

#include <array>
#include <atomic>
#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

#include "haylen/gpu/Device.hpp"
#include "haylen/math/Rect2D.hpp"

namespace haylen::graphics {

// Which tiles of a sparse texture the draws of a frame ask for, which ones it holds, and the table that a program reads to raise its lookups to the finest level that is there. The table splits the texture into cells, four along each side of a tile of the largest level, and names for each one the finest level whose tiles are held around the cell with those of every smaller level.
class TextureTiles final {
  public:
    // A tile by its mip level, its column and its row.
    struct Tile {
        int level = 0;
        int column = 0;
        int row = 0;
    };

    // The cells of the table, and how many of them, with their part, the texture covers along each side.
    struct Grid {
        int columns = 0;
        int rows = 0;
        float width = 0.0F;
        float height = 0.0F;
    };

    // The cells of 4 bits that a word of the table holds, the first one in its lowest bits.
    static constexpr int kWordCells = 8;

    // Takes a layout whose tail starts after the first level.
    TextureTiles(const gpu::Device::TileLayout& tiles, int width, int height);

    // Asks for the tiles that a surface samples, by the rectangle of its texture coordinates, which repeats past 0 and 1, and by how many pixels of the screen the whole width of the texture covers, as `Device::requestLevels` takes them. Several threads may ask at once.
    void ask(const math::Rect2D& region, float pixels) noexcept;

    // Takes what was asked since the last call as asked in the frame of the number, and returns whether a surface asked at all.
    bool takeAsks(std::uint64_t frame) noexcept;

    // The tiles of every level before the tail, by one number each, from the largest level down.
    [[nodiscard]] std::size_t getCount() const noexcept {
        return held.size();
    }
    [[nodiscard]] Tile getTile(std::size_t index) const noexcept;

    // The last frame that asked for a tile, or 0 for one that none asked for.
    [[nodiscard]] std::uint64_t getSeen(std::size_t index) const noexcept {
        return seen[index];
    }
    [[nodiscard]] bool isHeld(std::size_t index) const noexcept {
        return held[index];
    }

    // Notes that a tile arrived or left, which the table then tells.
    void setHeld(std::size_t index, bool value);
    void clear() noexcept;

    [[nodiscard]] const Grid& getGrid() const noexcept {
        return grid;
    }
    [[nodiscard]] std::span<const std::uint32_t> getTable() const noexcept {
        return table;
    }

  private:
    // The size of a level in pixels, its tiles, and the number of the first one.
    struct Level {
        std::array<int, 2> size{};
        std::array<int, 2> tiles{};
        std::size_t first = 0;
    };

    // Places in a row along one side, which go on at the first one after the last.
    struct Run {
        int first = 0;
        int count = 0;
    };

    // The cells along each side of a tile of the largest level.
    static constexpr int kTileCells = 4;

    // The pixels of a level past an edge that a lookup beside it still reads: half of the 16 samples of the highest anisotropy, one pixel apart, and the neighbor that the last one blends.
    static constexpr float kMargin = 9.0F;

    // The cells that texture coordinates reach along a side that so many cells cover.
    [[nodiscard]] static Run findTouched(float from, float length, float covered, int count) noexcept;

    // The tiles of a level that lookups within the cells read, and the cells that a tile reaches, along one side.
    [[nodiscard]] Run findTiles(const Level& level, int side, Run cells) const noexcept;
    [[nodiscard]] Run findCells(const Level& level, int side, int tile) const noexcept;

    // The places of a range of a side of the length, all of them once the range covers it.
    [[nodiscard]] static Run wrap(int first, int last, int count) noexcept;

    [[nodiscard]] int findFinest(int column, int row) const noexcept;
    [[nodiscard]] bool holdsAround(const Level& level, int column, int row) const noexcept;

    std::array<int, 2> tileSize{};
    std::vector<Level> levels;
    std::array<int, 2> cells{};
    Grid grid{};
    std::vector<std::uint32_t> table;
    std::vector<bool> held;
    std::vector<std::uint64_t> seen;

    // A bit for each tile that a surface asked for.
    std::vector<std::atomic<std::uint64_t>> asked;
    std::atomic<bool> askedAny{false};
};

} // namespace haylen::graphics
