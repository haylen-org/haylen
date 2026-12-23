#pragma once

#include <cstddef>
#include <vector>

namespace haylen::procedural {

// Which tiles may sit next to which along every axis of a grid, and how often each tile appears, for the grids of both dimensions. The sides of a tile count its axes in their positive directions first and then in their negative ones, so in 2D they are right, down, left and up. Tiles are numbered from 0.
class TileRules final {
  public:
    static constexpr std::size_t kMaxTiles = 4096;
    static constexpr std::size_t kMaxAxes = 3;

    // Starts with no allowed neighbors and a weight of 1 for every tile. Throws `std::invalid_argument` without tiles or for more than `kMaxTiles`.
    TileRules(std::size_t tiles, std::size_t axes);

    // Lets `second` sit on the given side of `first`, which also lets `first` sit on the opposite side of `second`. Throws `std::out_of_range` for unknown tiles.
    void allow(std::size_t first, std::size_t second, std::size_t side);

    // Tiles with a weight of 0 never appear. Throws `std::out_of_range` for unknown tiles and `std::invalid_argument` for a weight that is negative or not finite.
    void setWeight(std::size_t tile, float weight);

    [[nodiscard]] bool isAllowed(std::size_t first, std::size_t second, std::size_t side) const noexcept;
    [[nodiscard]] float getWeight(std::size_t tile) const noexcept;
    [[nodiscard]] std::size_t getTileCount() const noexcept {
        return tileCount;
    }
    [[nodiscard]] std::size_t getAxisCount() const noexcept {
        return axisCount;
    }
    [[nodiscard]] std::size_t getSideCount() const noexcept {
        return allowed.size();
    }
    [[nodiscard]] std::size_t getOpposite(std::size_t side) const noexcept {
        return (side + axisCount) % allowed.size();
    }

  private:
    void requireTile(std::size_t tile) const;

    std::size_t tileCount;
    std::size_t axisCount;
    std::vector<float> weights;
    std::vector<std::vector<bool>> allowed;
};

} // namespace haylen::procedural
