#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <optional>
#include <span>
#include <utility>
#include <vector>

#include "haylen/procedural/TileRules.hpp"

namespace haylen::math {
class Random;
}

namespace haylen::procedural {

// Fills a grid of any dimension with tiles so that every pair of neighbors follows adjacency rules, the simple tiled model of Wave Function Collapse, which the generators of 2D and of 3D share. It settles the cell with the fewest choices left, picks one of its tiles by weight and spreads what that rules out, restarting when a cell runs out of tiles. The same generator state always gives the same tiles, to the bit on every platform.
class TileSolver final {
  public:
    // The largest count of cells times tiles that one solver tracks and the most attempts.
    static constexpr std::size_t kMaxStates = std::size_t{1} << 22;
    static constexpr int kMaxAttempts = 1000;

    // The cells along each axis, with 1 for an axis that the rules lack, and the axes whose opposite edges also match. The function `allows(cell, tile)` takes tiles away from single cells before the first choice, such as the cells that an app already set.
    struct Options {
        std::array<int, TileRules::kMaxAxes> size{1, 1, 1};
        std::array<bool, TileRules::kMaxAxes> periodic{};
        int attempts = 10;
        std::function<bool(std::size_t, std::size_t)> allows{};
    };

    // Returns the tile of every cell, the cells along the first axis next to each other, or nothing when every attempt ran into a contradiction. Throws `std::invalid_argument` for an axis without a cell, for more than `kMaxStates` cells times tiles or for attempts outside 1 to `kMaxAttempts`.
    [[nodiscard]] static std::optional<std::vector<std::int32_t>> solve(const TileRules& rules, const Options& options, math::Random& random);

    // Tells whether every pair of neighbors follows the rules. Cells that hold no tile of the rules break them.
    [[nodiscard]] static bool isValid(std::span<const std::int32_t> tiles, const TileRules& rules, const std::array<int, TileRules::kMaxAxes>& size, const std::array<bool, TileRules::kMaxAxes>& periodic) noexcept;

  private:
    // An unsettled cell waiting in the heap, which goes stale once the version of the cell moves on.
    struct Candidate {
        double entropy = 0.0;
        std::uint32_t cell = 0;
        std::uint32_t version = 0;
    };

    TileSolver(const TileRules& rules, const Options& settings);

    [[nodiscard]] std::optional<std::vector<std::int32_t>> run(math::Random& random);
    void reset(math::Random& random);
    [[nodiscard]] bool constrain();

    // Returns the cell next to a cell on a side, or nothing past an edge that is not periodic.
    [[nodiscard]] std::optional<std::size_t> findNeighbor(std::size_t cell, std::size_t side) const noexcept;

    // Tells whether the rules let some tile sit on every side of the tile where the cell has a neighbor.
    [[nodiscard]] bool canHaveNeighbors(std::size_t cell, std::size_t tile) const noexcept;
    void ban(std::size_t cell, std::size_t tile);
    [[nodiscard]] static bool isLater(const Candidate& lhs, const Candidate& rhs) noexcept;
    [[nodiscard]] std::optional<std::size_t> findLowestEntropy();
    void collapse(std::size_t cell, math::Random& random);
    [[nodiscard]] bool propagate();
    [[nodiscard]] std::vector<std::int32_t> readTiles() const;

    const Options& options;
    std::size_t tileCount;
    std::size_t axisCount;
    std::size_t sideCount;
    std::size_t cellCount;
    std::array<std::size_t, TileRules::kMaxAxes> strides{};
    std::vector<std::vector<std::vector<std::uint32_t>>> propagator;
    std::vector<double> weights;
    std::vector<double> weightLogWeights;
    std::vector<std::uint8_t> wave;
    std::vector<std::int32_t> compatible;
    std::vector<std::size_t> possibleCounts;
    std::vector<double> sumWeights;
    std::vector<double> sumWeightLogWeights;
    std::vector<double> noise;
    std::vector<std::pair<std::uint32_t, std::uint32_t>> stack;
    bool contradiction = false;
    std::vector<Candidate> heap;
    std::vector<std::uint32_t> versions;
    std::vector<std::uint32_t> changed;
    std::vector<std::uint8_t> pending;
};

} // namespace haylen::procedural
