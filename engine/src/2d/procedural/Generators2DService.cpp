#include "2d/procedural/Generators2DService.hpp"

#include <cstddef>
#include <format>
#include <stdexcept>
#include <string_view>
#include <utility>

#include "haylen/2d/procedural/Autotile2D.hpp"
#include "haylen/2d/procedural/CellularAutomaton2D.hpp"
#include "haylen/2d/procedural/DrunkardWalk2D.hpp"
#include "haylen/2d/procedural/Dungeon2D.hpp"
#include "haylen/2d/procedural/Maze2D.hpp"
#include "haylen/2d/procedural/WaveFunctionCollapse2D.hpp"
#include "haylen/2d/spatial/Cell2D.hpp"
#include "haylen/core/ContractError.hpp"
#include "haylen/math/Random.hpp"

namespace haylen::procedural2d {

Generators2DClient::Grid Generators2DService::generateCave(const Generators2DClient::CaveOptions& options) {
    math::Random random(options.seed);
    const CellularAutomaton2D::Options cave{
        .width = options.width,
        .height = options.height,
        .fillChance = options.fillChance,
        .steps = options.steps,
        .birthLimit = options.birthLimit,
        .survivalLimit = options.survivalLimit,
        .solidBorder = options.solidBorder,
    };
    try {
        return keep(CellularAutomaton2D::generate(cave, random));
    } catch (const std::invalid_argument& error) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, error.what());
    }
}

Generators2DClient::Grid Generators2DService::generateWalk(const Generators2DClient::WalkOptions& options) {
    math::Random random(options.seed);
    const DrunkardWalk2D::Options walk{.width = options.width, .height = options.height, .coverage = options.coverage, .walkers = options.walkers, .maxSteps = options.maxSteps};
    try {
        return keep(DrunkardWalk2D::generate(walk, random));
    } catch (const std::invalid_argument& error) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, error.what());
    }
}

Generators2DClient::Grid Generators2DService::generateDungeon(HaylenSink rooms, const Generators2DClient::DungeonOptions& options) {
    math::Random random(options.seed);
    const Dungeon2D::Options layout{
        .method = options.method,
        .width = options.width,
        .height = options.height,
        .minRoomSize = options.minRoomSize,
        .maxRoomSize = options.maxRoomSize,
        .minLeafSize = options.minLeafSize,
        .maxRooms = options.maxRooms,
        .roomAttempts = options.roomAttempts,
        .padding = options.padding,
    };
    std::optional<Dungeon2D::Result> dungeon;
    try {
        dungeon = Dungeon2D::generate(layout, random);
    } catch (const std::invalid_argument& error) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, error.what());
    }

    for (const Dungeon2D::Room& room : dungeon->rooms) {
        const HaylenProcedural2DGenerators2DRoom item = Generators2DClient::Room::toC({.x = room.x, .y = room.y, .width = room.width, .height = room.height, .next = nullptr});
        rooms.write(rooms.user, &item);
    }

    return keep(std::move(dungeon->grid));
}

Generators2DClient::Grid Generators2DService::generateMaze(const Generators2DClient::MazeOptions& options) {
    math::Random random(options.seed);
    try {
        return keep(Maze2D::generate(options.columns, options.rows, options.algorithm, random).toGrid());
    } catch (const std::invalid_argument& error) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, error.what());
    }
}

Generators2DClient::Grid Generators2DService::collapse(const Generators2DClient::Grid& sample, const Generators2DClient::CollapseOptions& options) {
    const spatial2d::CellGrid2D tiles = read(sample, "sample of a collapse");
    math::Random random(options.seed);
    std::optional<spatial2d::CellGrid2D> filled;
    try {
        const WaveFunctionCollapse2D::Rules rules = WaveFunctionCollapse2D::Rules::fromSample(tiles, {.periodic = options.periodic});
        filled = WaveFunctionCollapse2D::generate(rules, {.width = options.width, .height = options.height, .periodic = options.periodic, .attempts = options.attempts, .fixed = std::nullopt}, random);
    } catch (const std::invalid_argument& error) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, error.what());
    }

    if (!filled) {
        throw core::ContractError(HAYLEN_RESULT_FAILED, std::format("Every one of the {} attempts of the collapse ran into a contradiction, so the grid takes more attempts or another sample.", options.attempts));
    }

    return keep(std::move(*filled));
}

Generators2DClient::Grid Generators2DService::autotile(const Generators2DClient::Grid& terrain, const Generators2DClient::AutotileOptions& options) {
    const spatial2d::CellGrid2D cells = read(terrain, "terrain of an autotile");
    return keep(options.corners ? Autotile2D::apply8(cells, options.value, {.edgesMatch = options.edgesMatch}) : Autotile2D::apply4(cells, options.value, {.edgesMatch = options.edgesMatch}));
}

Generators2DClient::Grid Generators2DService::keep(spatial2d::CellGrid2D grid) {
    last = std::move(grid);
    return {.width = last->getWidth(), .height = last->getHeight(), .cells = last->getValues(), .next = nullptr};
}

spatial2d::CellGrid2D Generators2DService::read(const Generators2DClient::Grid& grid, std::string_view subject) {
    if (grid.width <= 0 || grid.height <= 0 || grid.cells.size() != static_cast<std::size_t>(grid.width) * static_cast<std::size_t>(grid.height)) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, std::format("The {} holds {} cells, which a grid of {} by {} cells does not match.", subject, grid.cells.size(), grid.width, grid.height));
    }

    try {
        spatial2d::CellGrid2D cells(grid.width, grid.height);
        for (int row = 0; row < grid.height; ++row) {
            for (int column = 0; column < grid.width; ++column) {
                const spatial2d::Cell2D cell{column, row};
                cells.set(cell, grid.cells[cells.indexOf(cell)]);
            }
        }

        return cells;
    } catch (const std::invalid_argument& error) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, error.what());
    }
}

} // namespace haylen::procedural2d
