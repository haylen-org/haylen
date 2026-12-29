#include "haylen/2d/procedural/WaveFunctionCollapse2D.hpp"

#include <algorithm>
#include <span>
#include <stdexcept>
#include <string>
#include <vector>

#include "haylen/math/Random.hpp"

namespace haylen::procedural2d {

const WaveFunctionCollapse2D::CheckOptions WaveFunctionCollapse2D::kDefaultCheck{};

WaveFunctionCollapse2D::Rules::Rules(std::size_t tiles) : rules(tiles, 2) {}

void WaveFunctionCollapse2D::Rules::allow(std::size_t first, std::size_t second, Direction direction) {
    rules.allow(first, second, static_cast<std::size_t>(direction));
}

void WaveFunctionCollapse2D::Rules::setWeight(std::size_t tile, float weight) {
    rules.setWeight(tile, weight);
}

bool WaveFunctionCollapse2D::Rules::isAllowed(std::size_t first, std::size_t second, Direction direction) const noexcept {
    return rules.isAllowed(first, second, static_cast<std::size_t>(direction));
}

WaveFunctionCollapse2D::Rules WaveFunctionCollapse2D::Rules::fromSample(const spatial2d::CellGrid2D& sample, const Learning& learning) {
    const std::span<const std::int32_t> cells = sample.getValues();
    const auto [lowest, highest] = std::ranges::minmax(cells);
    if (lowest < 0 || static_cast<std::size_t>(highest) >= kMaxTiles) {
        throw std::invalid_argument("Every cell of a sample must hold a tile number from 0 to " + std::to_string(kMaxTiles - 1) + ".");
    }

    Rules rules(static_cast<std::size_t>(highest) + 1);
    std::vector<float> counts(rules.getTileCount(), 0.0F);
    const int width = sample.getWidth();
    const int height = sample.getHeight();
    for (int y = 0; y < height; ++y) {
        for (int x = 0; x < width; ++x) {
            const auto tile = static_cast<std::size_t>(sample[{x, y}]);
            counts[tile] += 1.0F;
            if (x + 1 < width || learning.periodic) {
                rules.allow(tile, static_cast<std::size_t>(sample[{(x + 1) % width, y}]), Direction::Right);
            }

            if (y + 1 < height || learning.periodic) {
                rules.allow(tile, static_cast<std::size_t>(sample[{x, (y + 1) % height}]), Direction::Down);
            }
        }
    }

    for (std::size_t tile = 0; tile < counts.size(); ++tile) {
        rules.setWeight(tile, counts[tile]);
    }

    return rules;
}

std::optional<spatial2d::CellGrid2D> WaveFunctionCollapse2D::generate(const Rules& rules, const Options& options, math::Random& random) {
    procedural::TileSolver::Options settings{.size = {options.width, options.height, 1}, .periodic = {options.periodic, options.periodic, false}, .attempts = options.attempts};
    if (options.fixed) {
        if (options.fixed->getWidth() != options.width || options.fixed->getHeight() != options.height) {
            throw std::invalid_argument("The fixed cells must match the size of the output.");
        }

        settings.allows = [fixed = options.fixed->getValues()](std::size_t cell, std::size_t tile) { return fixed[cell] < 0 || static_cast<std::size_t>(fixed[cell]) == tile; };
    }

    const std::optional<std::vector<std::int32_t>> tiles = procedural::TileSolver::solve(rules.rules, settings, random);
    if (!tiles) {
        return std::nullopt;
    }

    spatial2d::CellGrid2D grid(options.width, options.height);
    for (int y = 0; y < options.height; ++y) {
        for (int x = 0; x < options.width; ++x) {
            grid.set({x, y}, (*tiles)[static_cast<std::size_t>(y) * static_cast<std::size_t>(options.width) + static_cast<std::size_t>(x)]);
        }
    }

    return grid;
}

bool WaveFunctionCollapse2D::isValid(const spatial2d::CellGrid2D& tiles, const Rules& rules, const CheckOptions& options) noexcept {
    return procedural::TileSolver::isValid(tiles.getValues(), rules.rules, {tiles.getWidth(), tiles.getHeight(), 1}, {options.periodic, options.periodic, false});
}

} // namespace haylen::procedural2d
