#include "haylen/3d/procedural/TileRuleSet3D.hpp"

#include <cstddef>

namespace haylen::procedural3d {

WaveFunctionCollapse3D::Rules TileRuleSet3D::start() const {
    if (sample) {
        return WaveFunctionCollapse3D::Rules::fromSample(*sample, {.periodic = periodicSample, .isTurned = isTurned, .turns = turns});
    }
    if (hasNames) {
        return WaveFunctionCollapse3D::Rules::fromSides(set);
    }

    std::vector<int> placed;
    placed.reserve(set.tiles.size());
    for (const WaveFunctionCollapse3D::SidedTile& tile : set.tiles) {
        placed.push_back(tile.turns);
    }

    WaveFunctionCollapse3D::Rules rules(placed);
    for (std::size_t tile = 0; tile < set.tiles.size(); ++tile) {
        rules.setWeight(tile, set.tiles[tile].weight);
    }

    return rules;
}

WaveFunctionCollapse3D::Rules TileRuleSet3D::build() const {
    WaveFunctionCollapse3D::Rules rules = start();
    for (const Pair& pair : allowed) {
        rules.allow(pair.first, pair.second, pair.direction, isTurned);
    }
    for (std::size_t tile = 0; tile < weights.size(); ++tile) {
        rules.setWeight(tile, weights[tile]);
    }

    return rules;
}

} // namespace haylen::procedural3d
