#include "haylen/procedural/TileSolver.hpp"

#include <algorithm>
#include <numeric>
#include <stdexcept>
#include <string>

#include "haylen/math/Math.hpp"
#include "haylen/math/Random.hpp"

namespace haylen::procedural {

// The solver keeps the tiles each cell may still take, and for every cell, tile and side how many tiles of the neighbor on that side still allow it. A tile whose count drops to zero on any side is banned, and bans spread from cell to cell.
TileSolver::TileSolver(const TileRules& rules, const Options& settings) : options(settings), tileCount(rules.getTileCount()), axisCount(rules.getAxisCount()), sideCount(rules.getSideCount()), cellCount(1) {
    for (std::size_t axis = 0; axis < axisCount; ++axis) {
        strides[axis] = cellCount;
        cellCount *= static_cast<std::size_t>(options.size[axis]);
    }

    propagator.resize(sideCount);
    for (std::size_t side = 0; side < sideCount; ++side) {
        propagator[side].resize(tileCount);
        for (std::size_t first = 0; first < tileCount; ++first) {
            for (std::size_t second = 0; second < tileCount; ++second) {
                if (rules.isAllowed(first, second, side)) {
                    propagator[side][first].push_back(static_cast<std::uint32_t>(second));
                }
            }
        }
    }

    for (std::size_t tile = 0; tile < tileCount; ++tile) {
        const auto weight = static_cast<double>(rules.getWeight(tile));
        weights.push_back(weight);
        weightLogWeights.push_back(weight > 0.0 ? weight * math::Math::log(weight) : 0.0);
    }

    wave.resize(cellCount * tileCount);
    compatible.resize(cellCount * tileCount * sideCount);
    possibleCounts.resize(cellCount);
    sumWeights.resize(cellCount);
    sumWeightLogWeights.resize(cellCount);
    noise.resize(cellCount);
}

std::optional<std::vector<std::int32_t>> TileSolver::run(math::Random& random) {
    for (int attempt = 0; attempt < options.attempts; ++attempt) {
        reset(random);

        if (!constrain()) {
            return std::nullopt;
        }

        while (true) {
            const std::optional<std::size_t> cell = findLowestEntropy();
            if (!cell) {
                return readTiles();
            }

            collapse(*cell, random);

            if (!propagate()) {
                break;
            }
        }
    }

    return std::nullopt;
}

void TileSolver::reset(math::Random& random) {
    std::fill(wave.begin(), wave.end(), std::uint8_t{1});

    for (std::size_t cell = 0; cell < cellCount; ++cell) {
        for (std::size_t tile = 0; tile < tileCount; ++tile) {
            for (std::size_t side = 0; side < sideCount; ++side) {
                compatible[(cell * tileCount + tile) * sideCount + side] = static_cast<std::int32_t>(propagator[(side + axisCount) % sideCount][tile].size());
            }
        }

        possibleCounts[cell] = tileCount;
        noise[cell] = static_cast<double>(random.nextFloat()) * 1e-6;
    }

    double total = 0.0;
    double totalLog = 0.0;
    for (std::size_t tile = 0; tile < tileCount; ++tile) {
        total += weights[tile];
        totalLog += weightLogWeights[tile];
    }

    std::fill(sumWeights.begin(), sumWeights.end(), total);
    std::fill(sumWeightLogWeights.begin(), sumWeightLogWeights.end(), totalLog);
    stack.clear();
    contradiction = false;

    // Every cell enters the heap on the first search for the lowest entropy.
    heap.clear();
    versions.assign(cellCount, 0);
    changed.resize(cellCount);
    std::iota(changed.begin(), changed.end(), std::uint32_t{0});
    pending.assign(cellCount, 1);
}

// Bans the tiles that can never appear, then those that no neighbor of their cell can follow and those that the app takes away from single cells. The counts of a side that no tile fits start at zero and never fall to it, so no later step finds such a tile.
bool TileSolver::constrain() {
    for (std::size_t tile = 0; tile < tileCount; ++tile) {
        if (weights[tile] <= 0.0) {
            for (std::size_t cell = 0; cell < cellCount; ++cell) {
                ban(cell, tile);
            }
        }
    }

    for (std::size_t cell = 0; cell < cellCount; ++cell) {
        for (std::size_t tile = 0; tile < tileCount; ++tile) {
            if (!canHaveNeighbors(cell, tile) || (options.allows && !options.allows(cell, tile))) {
                ban(cell, tile);
            }
        }
    }

    return propagate() && !contradiction;
}

std::optional<std::size_t> TileSolver::findNeighbor(std::size_t cell, std::size_t side) const noexcept {
    const std::size_t axis = side % axisCount;
    const int size = options.size[axis];
    const auto place = static_cast<int>(cell / strides[axis] % static_cast<std::size_t>(size));
    int next = place + (side < axisCount ? 1 : -1);
    if (options.periodic[axis]) {
        next = (next + size) % size;
    } else if (next < 0 || next >= size) {
        return std::nullopt;
    }

    return cell + static_cast<std::size_t>(next) * strides[axis] - static_cast<std::size_t>(place) * strides[axis];
}

bool TileSolver::canHaveNeighbors(std::size_t cell, std::size_t tile) const noexcept {
    for (std::size_t side = 0; side < sideCount; ++side) {
        if (propagator[side][tile].empty() && findNeighbor(cell, side)) {
            return false;
        }
    }

    return true;
}

void TileSolver::ban(std::size_t cell, std::size_t tile) {
    std::uint8_t& possible = wave[cell * tileCount + tile];
    if (possible == 0) {
        return;
    }

    possible = 0;

    for (std::size_t side = 0; side < sideCount; ++side) {
        compatible[(cell * tileCount + tile) * sideCount + side] = 0;
    }

    stack.emplace_back(static_cast<std::uint32_t>(cell), static_cast<std::uint32_t>(tile));
    sumWeights[cell] -= weights[tile];
    sumWeightLogWeights[cell] -= weightLogWeights[tile];

    if (--possibleCounts[cell] == 0) {
        contradiction = true;
    }

    if (pending[cell] == 0) {
        pending[cell] = 1;
        changed.push_back(static_cast<std::uint32_t>(cell));
    }
}

bool TileSolver::isLater(const Candidate& lhs, const Candidate& rhs) noexcept {
    return lhs.entropy != rhs.entropy ? lhs.entropy > rhs.entropy : lhs.cell > rhs.cell;
}

// Returns the unsettled cell with the lowest entropy and then the lowest index, or nothing when every cell is settled. Cells whose tiles changed since the last search enter the heap again, and their older entries go stale.
std::optional<std::size_t> TileSolver::findLowestEntropy() {
    for (const std::uint32_t cell : changed) {
        pending[cell] = 0;
        ++versions[cell];

        if (possibleCounts[cell] > 1) {
            heap.push_back({.entropy = math::Math::log(sumWeights[cell]) - sumWeightLogWeights[cell] / sumWeights[cell] + noise[cell], .cell = cell, .version = versions[cell]});
            std::push_heap(heap.begin(), heap.end(), &isLater);
        }
    }

    changed.clear();

    while (!heap.empty()) {
        std::pop_heap(heap.begin(), heap.end(), &isLater);
        const Candidate candidate = heap.back();
        heap.pop_back();

        if (candidate.version == versions[candidate.cell]) {
            return candidate.cell;
        }
    }

    return std::nullopt;
}

void TileSolver::collapse(std::size_t cell, math::Random& random) {
    double target = static_cast<double>(random.nextFloat()) * sumWeights[cell];
    std::size_t chosen = tileCount;
    for (std::size_t tile = 0; tile < tileCount; ++tile) {
        if (wave[cell * tileCount + tile] == 0) {
            continue;
        }

        chosen = tile;
        target -= weights[tile];
        if (target < 0.0) {
            break;
        }
    }

    for (std::size_t tile = 0; tile < tileCount; ++tile) {
        if (tile != chosen) {
            ban(cell, tile);
        }
    }
}

bool TileSolver::propagate() {
    while (!stack.empty() && !contradiction) {
        const auto [cell, tile] = stack.back();
        stack.pop_back();
        for (std::size_t side = 0; side < sideCount; ++side) {
            const std::optional<std::size_t> neighbor = findNeighbor(cell, side);
            if (!neighbor) {
                continue;
            }
            for (const std::uint32_t supported : propagator[side][tile]) {
                std::int32_t& count = compatible[(*neighbor * tileCount + supported) * sideCount + side];
                if (--count == 0) {
                    ban(*neighbor, supported);
                }
            }
        }
    }

    return !contradiction;
}

std::vector<std::int32_t> TileSolver::readTiles() const {
    std::vector<std::int32_t> tiles;
    tiles.reserve(cellCount);
    for (std::size_t cell = 0; cell < cellCount; ++cell) {
        const auto first = wave.begin() + static_cast<std::ptrdiff_t>(cell * tileCount);
        tiles.push_back(static_cast<std::int32_t>(std::find(first, first + static_cast<std::ptrdiff_t>(tileCount), std::uint8_t{1}) - first));
    }

    return tiles;
}

std::optional<std::vector<std::int32_t>> TileSolver::solve(const TileRules& rules, const Options& options, math::Random& random) {
    std::size_t states = rules.getTileCount();
    for (std::size_t axis = 0; axis < rules.getAxisCount(); ++axis) {
        if (options.size[axis] < 1) {
            throw std::invalid_argument("Wave function collapse needs at least one cell on each side.");
        }

        if (static_cast<std::size_t>(options.size[axis]) > kMaxStates / states) {
            throw std::invalid_argument("Wave function collapse tracks at most " + std::to_string(kMaxStates) + " cells times tiles, so the output or the tile set is too large.");
        }

        states *= static_cast<std::size_t>(options.size[axis]);
    }

    if (options.attempts < 1 || options.attempts > kMaxAttempts) {
        throw std::invalid_argument("Wave function collapse takes from 1 to " + std::to_string(kMaxAttempts) + " attempts.");
    }

    return TileSolver(rules, options).run(random);
}

bool TileSolver::isValid(std::span<const std::int32_t> tiles, const TileRules& rules, const std::array<int, TileRules::kMaxAxes>& size, const std::array<bool, TileRules::kMaxAxes>& periodic) noexcept {
    for (std::size_t cell = 0; cell < tiles.size(); ++cell) {
        if (tiles[cell] < 0 || static_cast<std::size_t>(tiles[cell]) >= rules.getTileCount()) {
            return false;
        }

        std::size_t stride = 1;
        for (std::size_t axis = 0; axis < rules.getAxisCount(); ++axis) {
            const auto length = static_cast<std::size_t>(size[axis]);
            const std::size_t place = cell / stride % length;
            if (place + 1 < length || periodic[axis]) {
                const std::int32_t next = tiles[cell - place * stride + (place + 1) % length * stride];
                if (next < 0 || !rules.isAllowed(static_cast<std::size_t>(tiles[cell]), static_cast<std::size_t>(next), axis)) {
                    return false;
                }
            }

            stride *= length;
        }
    }

    return true;
}

} // namespace haylen::procedural
