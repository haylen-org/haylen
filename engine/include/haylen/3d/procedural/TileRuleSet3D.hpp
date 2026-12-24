#pragma once

#include <array>
#include <optional>
#include <vector>

#include "haylen/3d/procedural/TileGrid3D.hpp"
#include "haylen/3d/procedural/WaveFunctionCollapse3D.hpp"

namespace haylen::procedural3d {

// What an app, a script or a plugin says about the rules of its tiles, as values that a job turns into the rules, since a set of many tiles pairs each one with every other: a sample, the names on the sides of the tiles, or tiles without names whose neighbors only the pairs of `allowed` tell.
class TileRuleSet3D final {
  public:
    // Two tiles that may sit next to each other, the second one on a side of the first one.
    struct Pair {
        TileGrid3D::Tile first{};
        TileGrid3D::Tile second{};
        WaveFunctionCollapse3D::Direction direction = WaveFunctionCollapse3D::Direction::Right;
    };

    // The tiles with their names, and whether any tile has a name.
    WaveFunctionCollapse3D::SidedSet set{};
    bool hasNames = false;

    // The sample, which takes the place of the tiles, the axes that it repeats along and the quarter turns that its tiles know apart.
    std::optional<TileGrid3D> sample{};
    std::array<bool, 3> periodicSample{};
    std::vector<int> turns{};

    // More pairs, whether they and the pairs of the sample also hold in their four quarter turns, and the weights that replace those of the first tiles.
    std::vector<Pair> allowed{};
    bool isTurned = false;
    std::vector<float> weights{};

    // Makes the rules. Throws `std::invalid_argument` and `std::out_of_range` as `WaveFunctionCollapse3D::Rules` does.
    [[nodiscard]] WaveFunctionCollapse3D::Rules build() const;

  private:
    [[nodiscard]] WaveFunctionCollapse3D::Rules start() const;
};

} // namespace haylen::procedural3d
