#pragma once

#include <cstdint>
#include <optional>
#include <vector>

namespace haylen::graphics3d {

// The places of the reflection probes in the pages of an image, which every page holds at one size. A probe takes a square for its first level with half its width beside it for the smaller ones, so its block is one and a half sides wide and one side high. Blocks of one side stand next to each other on shelves as high as the side, and a shelf that empties gives its room back.
class ProbeTiles3D final {
  public:
    // The page of a probe, the corner of its block and the side of its first level, in texels.
    struct Tile {
        int page = 0;
        int x = 0;
        int y = 0;
        int side = 0;

        friend bool operator==(const Tile&, const Tile&) = default;
    };

    // Takes the size of a page in texels, whose width holds at most 64 blocks of the smallest side that the probes ask for, and the most pages.
    ProbeTiles3D(int pageWidth, int pageHeight, int maxPages) noexcept;

    // The place of a new probe in the first page with room for it, or nothing once no page has any.
    [[nodiscard]] std::optional<Tile> take(int side);

    // Gives the place of a probe back.
    void release(const Tile& tile);

    // The pages up to the last one that holds a probe.
    [[nodiscard]] int getPageCount() const noexcept;

    // The largest power of 2 whose block fits a page.
    [[nodiscard]] int getLargestSide() const noexcept;

  private:
    // A row of blocks of one side in a page, with a bit for each block that a probe holds.
    struct Shelf {
        int page = 0;
        int y = 0;
        int side = 0;
        std::uint64_t taken = 0;
    };

    [[nodiscard]] static int getBlockWidth(int side) noexcept {
        return side + side / 2;
    }

    // The highest free row of a page for a shelf of a side, or nothing for a page without room for it.
    [[nodiscard]] std::optional<int> findRow(int page, int side) const noexcept;

    int width = 0;
    int height = 0;
    int pages = 0;
    std::vector<Shelf> shelves;
};

} // namespace haylen::graphics3d
