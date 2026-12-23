#include "haylen/3d/procedural/WaveFunctionCollapse3D.hpp"

#include <algorithm>
#include <format>
#include <stdexcept>

#include "haylen/math/Random.hpp"

namespace haylen::procedural3d {

WaveFunctionCollapse3D::Rules::Rules(std::span<const int> turns) : firsts(countTurns(turns)), rules(firsts.back(), 3) {
    for (std::size_t tile = 0; tile < turns.size(); ++tile) {
        setWeight(tile, 1.0F);
    }
}

std::vector<std::size_t> WaveFunctionCollapse3D::Rules::countTurns(std::span<const int> turns) {
    std::vector<std::size_t> firsts{0};
    firsts.reserve(turns.size() + 1);
    for (const int count : turns) {
        if (count != 1 && count != 2 && count != TileGrid3D::kTurns) {
            throw std::invalid_argument("A tile of a wave function collapse in 3D knows 1, 2 or 4 quarter turns.");
        }

        firsts.push_back(firsts.back() + static_cast<std::size_t>(count));
    }

    return firsts;
}

std::optional<std::size_t> WaveFunctionCollapse3D::Rules::findPlaced(TileGrid3D::Tile tile) const noexcept {
    if (tile.tile < 0 || static_cast<std::size_t>(tile.tile) >= getTileCount()) {
        return std::nullopt;
    }

    const auto index = static_cast<std::size_t>(tile.tile);
    const int turns = getTurns(index);
    return firsts[index] + static_cast<std::size_t>(((tile.turns % turns) + turns) % turns);
}

std::size_t WaveFunctionCollapse3D::Rules::requirePlaced(TileGrid3D::Tile tile) const {
    const std::optional<std::size_t> placed = findPlaced(tile);
    if (!placed) {
        throw std::out_of_range(std::format("The rules have no tile {}.", tile.tile));
    }

    return *placed;
}

TileGrid3D::Tile WaveFunctionCollapse3D::Rules::getPlaced(std::size_t placed) const noexcept {
    const auto after = std::ranges::upper_bound(firsts, placed);
    const auto tile = static_cast<std::size_t>(after - firsts.begin()) - 1;
    return {static_cast<std::int32_t>(tile), static_cast<int>(placed - firsts[tile])};
}

void WaveFunctionCollapse3D::Rules::allow(TileGrid3D::Tile first, TileGrid3D::Tile second, Direction direction, bool isTurned) {
    for (int turns = 0; turns < (isTurned ? TileGrid3D::kTurns : 1); ++turns) {
        const std::size_t one = requirePlaced({first.tile, first.turns + turns});
        const std::size_t other = requirePlaced({second.tile, second.turns + turns});
        rules.allow(one, other, static_cast<std::size_t>(turn(direction, turns)));
    }
}

void WaveFunctionCollapse3D::Rules::setWeight(std::size_t tile, float weight) {
    if (tile >= getTileCount()) {
        throw std::out_of_range(std::format("The rules have no tile {}.", tile));
    }

    for (std::size_t placed = firsts[tile]; placed < firsts[tile + 1]; ++placed) {
        rules.setWeight(placed, weight / static_cast<float>(getTurns(tile)));
    }
}

bool WaveFunctionCollapse3D::Rules::isAllowed(TileGrid3D::Tile first, TileGrid3D::Tile second, Direction direction) const noexcept {
    const std::optional<std::size_t> one = findPlaced(first);
    const std::optional<std::size_t> other = findPlaced(second);
    return one && other && rules.isAllowed(*one, *other, static_cast<std::size_t>(direction));
}

float WaveFunctionCollapse3D::Rules::getWeight(std::size_t tile) const noexcept {
    float weight = 0.0F;
    if (tile < getTileCount()) {
        for (std::size_t placed = firsts[tile]; placed < firsts[tile + 1]; ++placed) {
            weight += rules.getWeight(placed);
        }
    }

    return weight;
}

WaveFunctionCollapse3D::Rules::Names::Names(const SidedSet& set) {
    for (const SidedTile& tile : set.tiles) {
        std::array<std::size_t, kSides>& numbered = sides.emplace_back();
        std::ranges::transform(tile.sides, numbered.begin(), [this](const std::string& name) { return add(name); });
    }

    for (const std::string& name : set.oneSided) {
        const std::size_t number = add(name);
        std::erase(partners[number], number);
    }

    for (const auto& [first, second] : set.connections) {
        const std::size_t one = add(first);
        const std::size_t other = add(second);
        partners[one].push_back(other);
        partners[other].push_back(one);
    }

    for (const std::string& name : set.aligned) {
        aligned[add(name)] = true;
    }
}

std::size_t WaveFunctionCollapse3D::Rules::Names::add(const std::string& name) {
    const auto [found, isNew] = numbers.try_emplace(name, numbers.size());
    if (isNew) {
        partners.push_back({found->second});
        aligned.push_back(false);
    }

    return found->second;
}

bool WaveFunctionCollapse3D::Rules::Names::fits(std::size_t first, std::size_t second) const {
    return std::ranges::find(partners[first], second) != partners[first].end();
}

std::size_t WaveFunctionCollapse3D::Rules::Names::getSide(TileGrid3D::Tile tile, Direction direction) const {
    return sides[static_cast<std::size_t>(tile.tile)][static_cast<std::size_t>(turn(direction, -tile.turns))];
}

WaveFunctionCollapse3D::Rules WaveFunctionCollapse3D::Rules::fromSides(const SidedSet& set) {
    std::vector<int> turns;
    for (std::size_t tile = 0; tile < set.tiles.size(); ++tile) {
        const SidedTile& item = set.tiles[tile];
        const auto missing = std::ranges::find_if(item.sides, [](const std::string& side) { return side.empty(); });
        if (missing != item.sides.end()) {
            const auto direction = static_cast<Direction>(missing - item.sides.begin());
            throw std::invalid_argument(std::format("The tile {} of the rules has no name on its side \"{}\".", tile, core::EnumNames<Direction>::name(direction)));
        }

        turns.push_back(item.turns);
    }

    Rules rules(turns);
    rules.names = Names(set);
    for (std::size_t tile = 0; tile < set.tiles.size(); ++tile) {
        rules.setWeight(tile, set.tiles[tile].weight);
    }

    // Each pair of tiles meets once along each axis, since `allow` also lets the first sit on the opposite side of the second.
    const std::size_t count = rules.rules.getTileCount();
    for (std::size_t one = 0; one < count; ++one) {
        const TileGrid3D::Tile first = rules.getPlaced(one);
        for (std::size_t other = 0; other < count; ++other) {
            const TileGrid3D::Tile second = rules.getPlaced(other);
            for (const Direction direction : {Direction::Right, Direction::Up, Direction::Back}) {
                const auto side = static_cast<std::size_t>(direction);
                const std::size_t near = rules.names.getSide(first, direction);
                const std::size_t far = rules.names.getSide(second, static_cast<Direction>(rules.rules.getOpposite(side)));
                const bool isAligned = direction != Direction::Up || first.turns == second.turns || (!rules.names.aligned[near] && !rules.names.aligned[far]);
                if (isAligned && rules.names.fits(near, far)) {
                    rules.rules.allow(one, other, side);
                }
            }
        }
    }

    return rules;
}

WaveFunctionCollapse3D::Rules WaveFunctionCollapse3D::Rules::fromSample(const TileGrid3D& sample, const Learning& learning) {
    std::int32_t highest = TileGrid3D::kEmpty;
    bool hasTurns = learning.isTurned;
    for (const TileGrid3D::Tile& item : sample.getTiles()) {
        if (item.tile == TileGrid3D::kEmpty || static_cast<std::size_t>(item.tile) >= procedural::TileRules::kMaxTiles) {
            throw std::invalid_argument(std::format("Every cell of a sample must hold a tile number from 0 to {}.", procedural::TileRules::kMaxTiles - 1));
        }

        highest = std::max(highest, item.tile);
        hasTurns = hasTurns || item.turns != 0;
    }

    std::vector<int> turns(static_cast<std::size_t>(highest) + 1, hasTurns ? TileGrid3D::kTurns : 1);
    std::copy_n(learning.turns.begin(), std::min(learning.turns.size(), turns.size()), turns.begin());
    Rules rules(turns);
    std::vector<float> counts(rules.rules.getTileCount(), 0.0F);
    const std::array<int, 3> size{sample.getWidth(), sample.getHeight(), sample.getDepth()};
    const int copies = learning.isTurned ? TileGrid3D::kTurns : 1;
    for (int z = 0; z < size[2]; ++z) {
        for (int y = 0; y < size[1]; ++y) {
            for (int x = 0; x < size[0]; ++x) {
                const TileGrid3D::Tile tile = sample.getTile({x, y, z});
                for (int turned = 0; turned < copies; ++turned) {
                    counts[rules.requirePlaced({tile.tile, tile.turns + turned})] += 1.0F;
                }
                if (x + 1 < size[0] || learning.periodic[0]) {
                    rules.allow(tile, sample.getTile({(x + 1) % size[0], y, z}), Direction::Right, learning.isTurned);
                }
                if (y + 1 < size[1] || learning.periodic[1]) {
                    rules.allow(tile, sample.getTile({x, (y + 1) % size[1], z}), Direction::Up, learning.isTurned);
                }
                if (z + 1 < size[2] || learning.periodic[2]) {
                    rules.allow(tile, sample.getTile({x, y, (z + 1) % size[2]}), Direction::Back, learning.isTurned);
                }
            }
        }
    }

    for (std::size_t placed = 0; placed < counts.size(); ++placed) {
        rules.rules.setWeight(placed, counts[placed]);
    }

    return rules;
}

WaveFunctionCollapse3D::Direction WaveFunctionCollapse3D::turn(Direction direction, int turns) noexcept {
    // A quarter turn counterclockwise seen from above takes positive `x` to negative `z`.
    static constexpr std::array<Direction, 4> kRound{Direction::Right, Direction::Forward, Direction::Left, Direction::Back};
    const auto place = std::ranges::find(kRound, direction);
    if (place == kRound.end()) {
        return direction;
    }

    const int steps = static_cast<int>(place - kRound.begin()) + turns % 4 + 4;
    return kRound[static_cast<std::size_t>(steps % 4)];
}

WaveFunctionCollapse3D::Edges WaveFunctionCollapse3D::findEdges(const Rules& rules, const Options& options) {
    const std::size_t count = rules.rules.getTileCount();
    Edges edges{.open = std::vector<bool>(count * kSides, false), .closed = std::vector<bool>(count * kSides, false)};
    for (std::size_t placed = 0; placed < count; ++placed) {
        const TileGrid3D::Tile tile = rules.getPlaced(placed);
        for (std::size_t side = 0; side < kSides; ++side) {
            for (std::size_t other = 0; other < count && !edges.open[placed * kSides + side]; ++other) {
                edges.open[placed * kSides + side] = rules.rules.isAllowed(placed, other, side);
            }

            // A name that no tile and no connection holds fits nothing.
            if (!options.border[side].empty()) {
                const auto border = rules.names.numbers.find(options.border[side]);
                edges.closed[placed * kSides + side] = border == rules.names.numbers.end() || !rules.names.fits(rules.names.getSide(tile, static_cast<Direction>(side)), border->second);
            }
        }
    }

    return edges;
}

std::optional<TileGrid3D> WaveFunctionCollapse3D::generate(const Rules& rules, const Options& options, math::Random& random) {
    TileGrid3D grid(options.width, options.height, options.depth);
    if (options.fixed && (options.fixed->getWidth() != options.width || options.fixed->getHeight() != options.height || options.fixed->getDepth() != options.depth)) {
        throw std::invalid_argument("The fixed cells must match the size of the output.");
    }

    for (std::size_t side = 0; side < kSides; ++side) {
        if (options.border[side].empty()) {
            continue;
        }
        if (rules.names.sides.empty()) {
            throw std::invalid_argument("A border needs rules made from the names on the sides of tiles.");
        }
        if (options.periodic[side % 3]) {
            throw std::invalid_argument(std::format("The side \"{}\" of the output is periodic, so it has no border.", core::EnumNames<Direction>::name(static_cast<Direction>(side))));
        }
    }

    const std::array<int, 3> size{options.width, options.height, options.depth};
    const Edges edges = findEdges(rules, options);
    procedural::TileSolver::Options settings{.size = size, .periodic = options.periodic, .attempts = options.attempts};
    // clang-format off
    settings.allows = [&](std::size_t cell, std::size_t placed) {
        if (options.fixed) {
            const TileGrid3D::Tile& wanted = options.fixed->getTiles()[cell];
            if (wanted.tile != TileGrid3D::kEmpty && rules.requirePlaced(wanted) != placed) {
                return false;
            }
        }

        std::size_t stride = 1;
        for (std::size_t axis = 0; axis < size.size(); ++axis) {
            const auto length = static_cast<std::size_t>(size[axis]);
            const std::size_t place = cell / stride % length;
            const bool isLast = place + 1 == length && !options.periodic[axis];
            const bool isFirst = place == 0 && !options.periodic[axis];
            const std::size_t ahead = placed * kSides + axis;
            const std::size_t behind = ahead + size.size();
            if ((isLast ? edges.closed[ahead] : !edges.open[ahead]) || (isFirst ? edges.closed[behind] : !edges.open[behind])) {
                return false;
            }

            stride *= length;
        }

        return true;
    };
    // clang-format on
    const std::optional<std::vector<std::int32_t>> tiles = procedural::TileSolver::solve(rules.rules, settings, random);
    if (!tiles) {
        return std::nullopt;
    }

    std::size_t cell = 0;
    for (int z = 0; z < options.depth; ++z) {
        for (int y = 0; y < options.height; ++y) {
            for (int x = 0; x < options.width; ++x) {
                grid.setTile({x, y, z}, rules.getPlaced(static_cast<std::size_t>((*tiles)[cell++])));
            }
        }
    }

    return grid;
}

bool WaveFunctionCollapse3D::isValid(const TileGrid3D& tiles, const Rules& rules, const std::array<bool, 3>& periodic) {
    std::vector<std::int32_t> placed;
    placed.reserve(tiles.getTiles().size());
    for (const TileGrid3D::Tile& tile : tiles.getTiles()) {
        const std::optional<std::size_t> found = rules.findPlaced(tile);
        placed.push_back(found ? static_cast<std::int32_t>(*found) : TileGrid3D::kEmpty);
    }

    return procedural::TileSolver::isValid(placed, rules.rules, {tiles.getWidth(), tiles.getHeight(), tiles.getDepth()}, periodic);
}

} // namespace haylen::procedural3d
