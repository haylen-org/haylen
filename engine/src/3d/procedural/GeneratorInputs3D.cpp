#include "3d/procedural/GeneratorInputs3D.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdlib>
#include <format>
#include <iterator>
#include <limits>

#include "haylen/core/ContractEnums.hpp"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/ContractValues.hpp"

namespace haylen::procedural3d {

GeneratorInputs3D::Ground GeneratorInputs3D::toGround(const Generators3DClient::Heights& heights) {
    const std::int64_t samples = static_cast<std::int64_t>(heights.width) * heights.depth;
    if (heights.width < 1 || heights.depth < 1 || static_cast<std::uint64_t>(samples) != heights.heights.size()) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, std::format("A ground of {} by {} samples has {} heights. Give it one height for each sample.", heights.width, heights.depth, heights.heights.size()));
    }

    return {.grid = {.width = heights.width, .depth = heights.depth, .spacing = heights.spacing}, .heights = {heights.heights.begin(), heights.heights.end()}};
}

Erosion3D::Options GeneratorInputs3D::toErosion(const Generators3DClient::ErosionOptions& options) {
    Erosion3D::Options result;
    const Generators3DClient::Rain& rain = options.rain;
    if (rain.drops != 0) {
        result.rain = Erosion3D::Rain{.seed = rain.seed, .drops = rain.drops, .steps = rain.steps, .inertia = rain.inertia, .capacity = rain.capacity, .erosion = rain.erosion, .deposition = rain.deposition, .gravity = rain.gravity, .radius = rain.radius};
    }

    if (options.slides.passes != 0) {
        result.slides = Erosion3D::Slides{.passes = options.slides.passes, .restAngle = options.slides.restAngle, .rate = options.slides.rate};
    }

    return result;
}

TileRuleSet3D GeneratorInputs3D::toRules(const Generators3DClient::TileRules& rules) {
    TileRuleSet3D result;
    for (const HaylenProcedural3DGenerators3DTile& given : rules.tiles) {
        const Generators3DClient::Tile tile = Generators3DClient::Tile::fromC(given);
        const WaveFunctionCollapse3D::SidedTile& added = result.set.tiles.emplace_back(WaveFunctionCollapse3D::SidedTile{.sides = toSides(tile.sides), .turns = tile.turns, .weight = tile.weight});
        result.hasNames = result.hasNames || std::ranges::any_of(added.sides, [](const std::string& name) { return !name.empty(); });
    }

    for (const HaylenProcedural3DGenerators3DConnection& connection : rules.connections) {
        result.set.connections.emplace_back(core::ContractValues::fromC(connection.first), core::ContractValues::fromC(connection.second));
    }

    result.set.oneSided = toNames(rules.oneSided);
    result.set.aligned = toNames(rules.aligned);
    result.sample = toGrid(rules.sample);
    result.periodicSample = toAxes(rules.periodicSample);
    result.turns.assign(rules.sampleTurns.begin(), rules.sampleTurns.end());
    result.weights.assign(rules.weights.begin(), rules.weights.end());
    result.isTurned = rules.turned;
    for (const HaylenProcedural3DGenerators3DPair& given : rules.pairs) {
        const Generators3DClient::Pair pair = Generators3DClient::Pair::fromC(given);
        const auto direction = core::ContractEnums::convert<WaveFunctionCollapse3D::Direction>(pair.direction, "direction");
        result.allowed.push_back({.first = toTile(pair.first, pair.firstTurns), .second = toTile(pair.second, pair.secondTurns), .direction = direction});
    }

    return result;
}

WaveFunctionCollapse3D::Options GeneratorInputs3D::toOptions(const Generators3DClient::CollapseOptions& options) {
    return {
        .width = options.width,
        .height = options.height,
        .depth = options.depth,
        .periodic = toAxes(options.periodic),
        .attempts = options.attempts,
        .fixed = toGrid(options.fixed),
        .border = toSides(options.border),
    };
}

GeneratorInputs3D::BlockBox GeneratorInputs3D::toBox(const Generators3DClient::BlockOptions& options, const Ground& ground) {
    const auto isNear = [](int place) { return place >= -VoxelVolume3D::kMaxCell && place <= VoxelVolume3D::kMaxCell; };
    const bool fits = options.height >= 1 && options.height <= VoxelVolume3D::kMaxCell && ground.heights.size() <= VoxelVolume3D::kMaxFill / static_cast<std::size_t>(options.height);
    if (!isNear(options.x) || !isNear(options.y) || !isNear(options.z) || !fits) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, std::format("A box of blocks needs a height of at least 1, holds up to {} blocks and starts at most {} blocks from the middle of the world.", VoxelVolume3D::kMaxFill, VoxelVolume3D::kMaxCell));
    }

    BlockBox box{.first = {options.x, options.y, options.z}, .height = options.height};
    for (const HaylenProcedural3DGenerators3DLayer& layer : options.layers) {
        box.layers.push_back({.block = toBlock(layer.block), .thickness = layer.thickness});
    }

    const spatial3d::Cell3D last{options.x + ground.grid.width - 1, options.y + options.height - 1, options.z + ground.grid.depth - 1};
    for (const HaylenProcedural3DGenerators3DVeins& given : options.veins) {
        const Generators3DClient::Veins veins = Generators3DClient::Veins::fromC(given);
        VoxelVolume3D::Veins added{.block = toBlock(veins.block), .level = veins.level, .seed = veins.noise.seed, .frequency = veins.noise.frequency, .fractal = toFractal(veins.noise)};
        added.low = {options.x, std::max(veins.bottom, options.y), options.z};
        added.high = {last.x, std::min(veins.top, last.y), last.z};
        if (veins.replacesOne) {
            added.replaces = toBlock(veins.replaced);
        }

        // Veins above or below the box leave it as it is.
        if (added.low.y <= added.high.y) {
            box.veins.push_back(added);
        }
    }

    return box;
}

std::optional<TileGrid3D> GeneratorInputs3D::toGrid(const Generators3DClient::TileGrid& grid) {
    if (grid.tiles.empty()) {
        return std::nullopt;
    }

    TileGrid3D result = core::ContractError::asInvalidResult([&grid] { return TileGrid3D(grid.width, grid.height, grid.depth); });
    if (grid.tiles.size() != result.getTiles().size() || (!grid.turns.empty() && grid.turns.size() != grid.tiles.size())) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, std::format("A box of {} by {} by {} cells has {} tiles and {} turns. Give it one tile for each cell, and one turn for each or none.", grid.width, grid.height, grid.depth, grid.tiles.size(), grid.turns.size()));
    }

    std::size_t index = 0;
    // clang-format off
    core::ContractError::asInvalidResult([&] {
        for (int z = 0; z < grid.depth; ++z) {
            for (int y = 0; y < grid.height; ++y) {
                for (int x = 0; x < grid.width; ++x, ++index) {
                    result.setTile({x, y, z}, toTile(grid.tiles[index], grid.turns.empty() ? 0 : grid.turns[index]));
                }
            }
        }
    });
    // clang-format on
    return result;
}

TileGrid3D::Tile GeneratorInputs3D::toTile(std::int32_t tile, std::int32_t turns) noexcept {
    const int wrapped = (turns % TileGrid3D::kTurns + TileGrid3D::kTurns) % TileGrid3D::kTurns;
    return {.tile = tile, .turns = wrapped};
}

std::array<std::string, WaveFunctionCollapse3D::kSides> GeneratorInputs3D::toSides(const Generators3DClient::Sides& sides) {
    return {std::string(sides.right), std::string(sides.up), std::string(sides.back), std::string(sides.left), std::string(sides.down), std::string(sides.forward)};
}

std::array<bool, 3> GeneratorInputs3D::toAxes(const Generators3DClient::Axes& axes) noexcept {
    return {axes.x, axes.y, axes.z};
}

std::vector<std::string> GeneratorInputs3D::toNames(std::span<const HaylenString> names) {
    std::vector<std::string> result;
    std::ranges::transform(names, std::back_inserter(result), [](HaylenString name) { return std::string(core::ContractValues::fromC(name)); });
    return result;
}

VoxelVolume3D::Block GeneratorInputs3D::toBlock(std::int32_t block) {
    if (block < 0 || block > std::numeric_limits<VoxelVolume3D::Block>::max()) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, std::format("The block {} is no block. Blocks are numbers from 0 to {}, and 0 is air.", block, std::numeric_limits<VoxelVolume3D::Block>::max()));
    }

    return static_cast<VoxelVolume3D::Block>(block);
}

math::Noise3D::FractalOptions GeneratorInputs3D::toFractal(const Generators3DClient::Noise& noise) {
    return {
        .basis = core::ContractEnums::convert<math::Noise3D::Basis>(noise.basis, "basis of a noise"),
        .fractal = core::ContractEnums::convert<math::Noise3D::Fractal>(noise.fractal, "fractal of a noise"),
        .octaves = noise.octaves,
        .lacunarity = noise.lacunarity,
        .gain = noise.gain,
        .pingPongStrength = noise.pingPongStrength,
    };
}

} // namespace haylen::procedural3d
