#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <unordered_map>
#include <utility>
#include <vector>

#include "haylen/3d/procedural/TileGrid3D.hpp"
#include "haylen/core/EnumTable.hpp"
#include "haylen/procedural/TileRules.hpp"
#include "haylen/procedural/TileSolver.hpp"

namespace haylen::math {
class Random;
}

namespace haylen::procedural3d {

// Fills a box with tiles and their quarter turns so that every pair of neighbors follows adjacency rules, such as a building of rooms and stairs or a city, with the solver `procedural::TileSolver` that both dimensions share. The rules come from the names on the sides of the tiles, from a sample or from single pairs.
class WaveFunctionCollapse3D final {
  public:
    // The directions follow the sides of `procedural::TileRules`: right, up and back along positive `x`, `y` and `z`, and left, down and forward against them.
    enum class Direction : std::uint8_t {
        Right,
        Up,
        Back,
        Left,
        Down,
        Forward,
    };

    static constexpr std::size_t kSides = 6;

    // A tile with a name on each side, in the order of `Direction` and as it stands without a turn. It appears with its first 1, 2 or 4 quarter turns, so a tile that looks the same from every side takes 1 and a straight road 2.
    struct SidedTile {
        std::array<std::string, kSides> sides{};
        int turns = 1;
        float weight = 1.0F;
    };

    // Two sides that touch need the same name or one of the pairs of `connections`, and the names of `oneSided` fit only through a pair, such as the upper end of a stair. Above one another, the names of `aligned` also need the same turns on both tiles, such as the two halves of a stair.
    struct SidedSet {
        std::vector<SidedTile> tiles{};
        std::vector<std::pair<std::string, std::string>> connections{};
        std::vector<std::string> oneSided{};
        std::vector<std::string> aligned{};
    };

    // How a sample teaches its rules. A periodic sample also pairs the cells across opposite edges. A sample that is `turned` teaches each of its pairs in its four quarter turns too. The list `turns` holds the 1, 2 or 4 quarter turns that each tile knows apart, and a tile past the list knows four, or one in a sample that turns no tile and is not turned.
    struct Learning {
        std::array<bool, 3> periodic{};
        bool isTurned = false;
        std::span<const int> turns{};
    };

    // Which tiles may sit next to which, and how often each tile appears. Tiles are numbered from 0.
    class Rules final {
      public:
        // Starts with no allowed neighbors and a weight of 1 for every tile, which knows apart the 1, 2 or 4 quarter turns that the list holds for it. Throws `std::invalid_argument` without tiles, for other turns or for more than `procedural::TileRules::kMaxTiles` tiles with their turns.
        explicit Rules(std::span<const int> turns);

        // Throws `std::invalid_argument` like the constructor, or for a side without a name.
        [[nodiscard]] static Rules fromSides(const SidedSet& set);

        // Learns the neighbors and how often each tile stands each way. Throws `std::invalid_argument` for a sample with an empty cell.
        [[nodiscard]] static Rules fromSample(const TileGrid3D& sample, const Learning& learning);

        // Lets `second` sit on the given side of `first`, each with its turns, which also lets `first` sit on the opposite side of `second`. A rule that is `turned` holds in its four quarter turns. Throws `std::out_of_range` for unknown tiles.
        void allow(TileGrid3D::Tile first, TileGrid3D::Tile second, Direction direction, bool isTurned = false);

        // The turns of a tile share its weight evenly, and tiles with a weight of 0 never appear. Throws `std::out_of_range` for unknown tiles and `std::invalid_argument` for a weight that is negative or not finite.
        void setWeight(std::size_t tile, float weight);

        [[nodiscard]] bool isAllowed(TileGrid3D::Tile first, TileGrid3D::Tile second, Direction direction) const noexcept;
        [[nodiscard]] float getWeight(std::size_t tile) const noexcept;

        // The quarter turns that a tile knows apart, or 0 for an unknown tile.
        [[nodiscard]] int getTurns(std::size_t tile) const noexcept {
            return tile + 1 < firsts.size() ? static_cast<int>(firsts[tile + 1] - firsts[tile]) : 0;
        }
        [[nodiscard]] std::size_t getTileCount() const noexcept {
            return firsts.size() - 1;
        }

      private:
        friend class WaveFunctionCollapse3D;

        // Returns where the turns of each tile start among the tiles of the solver, with their count at the end.
        [[nodiscard]] static std::vector<std::size_t> countTurns(std::span<const int> turns);

        // The tile of the solver that stands for a tile with its turns, or nothing for an unknown tile.
        [[nodiscard]] std::optional<std::size_t> findPlaced(TileGrid3D::Tile tile) const noexcept;
        [[nodiscard]] std::size_t requirePlaced(TileGrid3D::Tile tile) const;
        [[nodiscard]] TileGrid3D::Tile getPlaced(std::size_t placed) const noexcept;

        // The names on the sides of the tiles as numbers, so pairs of tiles compare numbers. Each name lists the ones that it fits, itself among them unless it is one-sided. Only rules from sides know them.
        struct Names {
            std::unordered_map<std::string, std::size_t> numbers{};
            std::vector<std::vector<std::size_t>> partners{};
            std::vector<bool> aligned{};
            std::vector<std::array<std::size_t, kSides>> sides{};

            Names() = default;
            explicit Names(const SidedSet& set);

            [[nodiscard]] std::size_t add(const std::string& name);
            [[nodiscard]] bool fits(std::size_t first, std::size_t second) const;

            // The number of the name that a tile shows on a side with its turns.
            [[nodiscard]] std::size_t getSide(TileGrid3D::Tile tile, Direction direction) const;
        };

        std::vector<std::size_t> firsts;
        procedural::TileRules rules;
        Names names{};
    };

    // Fixed cells hold the tile a cell must take, and empty ones leave it free. A name in `border` is the side that everything outside the box shows on that side of it, such as `ground` below, so only tiles that connect with it touch that border, and an empty name leaves it free.
    struct Options {
        int width = 16;
        int height = 4;
        int depth = 16;
        std::array<bool, 3> periodic{};
        int attempts = 10;
        std::optional<TileGrid3D> fixed{};
        std::array<std::string, kSides> border{};
    };

    // Along which axes a check also looks at the pairs of neighbors across opposite edges.
    struct CheckOptions {
        std::array<bool, 3> periodic{};
    };

    // Returns the tile of every cell, or nothing when every attempt ran into a contradiction. The same generator state always gives the same tiles. Throws `std::invalid_argument` for a fixed grid of another size, a border without rules from sides or a border across a periodic side, and as `procedural::TileSolver::solve` does.
    [[nodiscard]] static std::optional<TileGrid3D> generate(const Rules& rules, const Options& options, math::Random& random);

    // Tells whether every pair of neighbors in the grid follows the rules. Cells that hold no tile of the rules break them.
    [[nodiscard]] static bool isValid(const TileGrid3D& tiles, const Rules& rules, const CheckOptions& options = kDefaultCheck);

    // The direction after some quarter turns around `y`.
    [[nodiscard]] static Direction turn(Direction direction, int turns) noexcept;

  private:
    static const CheckOptions kDefaultCheck;

    // Tells for every side of every tile of the solver whether its name keeps it from the border of the box on that side.
    [[nodiscard]] static std::vector<bool> findClosedSides(const Rules& rules, const Options& options);
};

} // namespace haylen::procedural3d

namespace haylen::core {

template <> struct EnumNames<haylen::procedural3d::WaveFunctionCollapse3D::Direction> : EnumTable<haylen::procedural3d::WaveFunctionCollapse3D::Direction> {
    static constexpr std::array<Entry, 6> kNames{{{"right", Value::Right}, {"up", Value::Up}, {"back", Value::Back}, {"left", Value::Left}, {"down", Value::Down}, {"forward", Value::Forward}}};
};

} // namespace haylen::core
