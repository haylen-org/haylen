#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string_view>

#include "haylen/2d/spatial/CellGrid2D.hpp"
#include "haylen/core/EnumTable.hpp"
#include "haylen/procedural/TileRules.hpp"
#include "haylen/procedural/TileSolver.hpp"

namespace haylen::math {
class Random;
}

namespace haylen::procedural2d {

// Fills a map with tiles so that every pair of neighbors follows adjacency rules, with the solver `procedural::TileSolver` that both dimensions share.
class WaveFunctionCollapse2D final {
  public:
    // The largest count of tiles, the largest count of cells times tiles that one solver tracks and the most attempts.
    static constexpr std::size_t kMaxTiles = procedural::TileRules::kMaxTiles;
    static constexpr std::size_t kMaxStates = procedural::TileSolver::kMaxStates;
    static constexpr int kMaxAttempts = procedural::TileSolver::kMaxAttempts;

    // The directions follow the sides of `procedural::TileRules`.
    enum class Direction : std::uint8_t {
        Right,
        Down,
        Left,
        Up,
    };

    // How a sample teaches its rules. A periodic sample also pairs the cells across opposite edges.
    struct Learning {
        bool periodic = false;
    };

    // Which tiles may sit next to which, and how often each tile appears. Tiles are numbered from 0.
    class Rules final {
      public:
        // Starts with no allowed neighbors and a weight of 1 for every tile. Throws `std::invalid_argument` without tiles.
        explicit Rules(std::size_t tiles);

        // Learns the neighbors and the tile frequencies of a sample whose cells hold tile numbers. Throws `std::invalid_argument` for negative cells.
        [[nodiscard]] static Rules fromSample(const spatial2d::CellGrid2D& sample, const Learning& learning);

        // Lets `second` sit on the given side of `first`, which also lets `first` sit on the opposite side of `second`. Throws `std::out_of_range` for unknown tiles.
        void allow(std::size_t first, std::size_t second, Direction direction);
        // Tiles with a weight of 0 never appear. Throws `std::out_of_range` for unknown tiles and `std::invalid_argument` for a weight that is negative or not finite.
        void setWeight(std::size_t tile, float weight);

        [[nodiscard]] bool isAllowed(std::size_t first, std::size_t second, Direction direction) const noexcept;
        [[nodiscard]] float getWeight(std::size_t tile) const noexcept {
            return rules.getWeight(tile);
        }
        [[nodiscard]] std::size_t getTileCount() const noexcept {
            return rules.getTileCount();
        }

      private:
        friend class WaveFunctionCollapse2D;

        procedural::TileRules rules;
    };

    // Fixed cells hold the tile a cell must take, or -1 to leave it free, and `fixed` must match the size when present. Periodic outputs also match the tiles across opposite edges.
    struct Options {
        int width = 32;
        int height = 32;
        bool periodic = false;
        int attempts = 10;
        std::optional<spatial2d::CellGrid2D> fixed{};
    };

    // Whether a check also looks at the pairs of neighbors across opposite edges.
    struct CheckOptions {
        bool periodic = false;
    };

    // Returns the tile of every cell, or nothing when every attempt ran into a contradiction. Throws `std::invalid_argument` when the fixed grid does not match the size.
    [[nodiscard]] static std::optional<spatial2d::CellGrid2D> generate(const Rules& rules, const Options& options, math::Random& random);

    // Tells whether every pair of neighbors in the grid follows the rules. Cells that hold no tile of the rules break them.
    [[nodiscard]] static bool isValid(const spatial2d::CellGrid2D& tiles, const Rules& rules, const CheckOptions& options = kDefaultCheck) noexcept;

  private:
    static const CheckOptions kDefaultCheck;
};

} // namespace haylen::procedural2d

namespace haylen::core {

template <> struct EnumNames<haylen::procedural2d::WaveFunctionCollapse2D::Direction> : EnumTable<haylen::procedural2d::WaveFunctionCollapse2D::Direction> {
    static constexpr std::array<Entry, 4> kNames{{{"right", Value::Right}, {"down", Value::Down}, {"left", Value::Left}, {"up", Value::Up}}};
};

} // namespace haylen::core
