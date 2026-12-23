#include "haylen/procedural/TileRules.hpp"

#include <cmath>
#include <stdexcept>
#include <string>

namespace haylen::procedural {

TileRules::TileRules(std::size_t tiles, std::size_t axes) : tileCount(tiles), axisCount(axes) {
    if (tiles == 0 || tiles > kMaxTiles) {
        throw std::invalid_argument("Wave function collapse needs from 1 to " + std::to_string(kMaxTiles) + " tiles.");
    }

    weights.assign(tiles, 1.0F);
    allowed.assign(axes * 2, std::vector<bool>(tiles * tiles, false));
}

void TileRules::requireTile(std::size_t tile) const {
    if (tile >= tileCount) {
        throw std::out_of_range("The rules have no tile " + std::to_string(tile) + ".");
    }
}

void TileRules::allow(std::size_t first, std::size_t second, std::size_t side) {
    requireTile(first);
    requireTile(second);
    allowed[side][first * tileCount + second] = true;
    allowed[getOpposite(side)][second * tileCount + first] = true;
}

void TileRules::setWeight(std::size_t tile, float weight) {
    requireTile(tile);

    if (!(weight >= 0.0F) || !std::isfinite(weight)) {
        throw std::invalid_argument("Tile weights must be finite and cannot be negative.");
    }

    weights[tile] = weight;
}

bool TileRules::isAllowed(std::size_t first, std::size_t second, std::size_t side) const noexcept {
    return first < tileCount && second < tileCount && allowed[side][first * tileCount + second];
}

float TileRules::getWeight(std::size_t tile) const noexcept {
    return tile < tileCount ? weights[tile] : 0.0F;
}

} // namespace haylen::procedural
