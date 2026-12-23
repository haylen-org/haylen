#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>
#include <vector>

namespace haylen::graphics3d {

// The places of the light of the reflection probes and of the grids of light probes in the pages of an image, which every page holds at one size. Blocks of one size stand next to each other on shelves as high as they are, and a shelf that empties gives its room back. A block that no view used for a frame gives its place up once another one needs the room, the one unused for longest first.
class ProbeTiles3D final {
  public:
    // The page of a block, its corner and its size in texels, with the number that names it, which no other block takes.
    struct Tile {
        int page = 0;
        int x = 0;
        int y = 0;
        int width = 0;
        int height = 0;
        std::uint32_t id = 0;
    };

    // Takes the size of a page in texels and the most pages.
    ProbeTiles3D(int pageWidth, int pageHeight, int maxPages) noexcept;

    [[nodiscard]] int getPageWidth() const noexcept {
        return width;
    }
    [[nodiscard]] int getPageHeight() const noexcept {
        return height;
    }

    void beginFrame(std::uint64_t value) noexcept;

    // The place of a new block in the first page with room for it, or nothing once the blocks in use leave none.
    [[nodiscard]] std::optional<Tile> take(int blockWidth, int blockHeight);

    // Moves a block to a place of another size, or returns nothing and leaves it, and every other block, where they are.
    [[nodiscard]] std::optional<Tile> resize(const Tile& tile, int blockWidth, int blockHeight);

    // Keeps a block for this frame and the next one. Returns `false` once the block gave its place up.
    [[nodiscard]] bool use(const Tile& tile) noexcept;

    // Gives the place of a block back.
    void release(const Tile& tile);

    // How many blocks in use left their place or fell out of use so far. Whoever found no room asks again once it grew, since only then can another try end otherwise.
    [[nodiscard]] std::uint64_t getVacancies() const noexcept {
        return vacancies;
    }

    // The pages up to the last one that holds a block.
    [[nodiscard]] int getPageCount() const noexcept;

  private:
    // A place on a shelf, with the number of its block, or 0 while it is free, and the frame that used it last.
    struct Slot {
        std::uint32_t id = 0;
        std::uint64_t usedFrame = 0;
    };

    // A row of blocks of one size in a page.
    struct Shelf {
        int page = 0;
        int y = 0;
        int width = 0;
        int height = 0;
        std::vector<Slot> slots;
    };

    // Whether a block keeps its place when another one needs the room.
    [[nodiscard]] bool isInUse(const Slot& slot) const noexcept {
        return slot.id != 0 && slot.usedFrame + 1 >= frame;
    }

    [[nodiscard]] std::optional<Tile> findRoom(int blockWidth, int blockHeight);

    // Frees the block that no view used for longest, or returns `false` while every one is in use.
    [[nodiscard]] bool evictOldest();

    void release(std::uint32_t id);

    // The highest free row of a page for a shelf of a height, or nothing for a page without room for it.
    [[nodiscard]] std::optional<int> findRow(int page, int blockHeight) const noexcept;

    int width = 0;
    int height = 0;
    int pages = 0;
    std::uint32_t lastId = 0;
    std::uint64_t frame = 0;
    std::uint64_t vacancies = 0;
    std::vector<Shelf> shelves;
};

} // namespace haylen::graphics3d
