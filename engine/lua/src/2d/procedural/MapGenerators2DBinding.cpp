#include "2d/procedural/MapGenerators2DBinding.hpp"

#include <algorithm>
#include <array>
#include <cstdint>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "2d/spatial/CellGrid2DBinding.hpp"
#include "haylen/2d/procedural/Autotile2D.hpp"
#include "haylen/2d/tiled/WangSet2D.hpp"
#include "haylen/core/EnumNames.hpp"
#include "haylen/lua/AsyncJob.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ClassBuilder.hpp"
#include "haylen/lua/Options.hpp"
#include "haylen/lua/Promise.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/Table.hpp"
#include "haylen/lua/TypeConverter.hpp"
#include "math/MathBinding.hpp"

namespace haylen::lua {

template <> struct Type<haylen::procedural2d::Maze2D> {
    static constexpr const char* kName = "haylen.Maze2D";
    using Storage = haylen::procedural2d::Maze2D;
};

template <> struct Type<haylen::procedural2d::WaveFunctionCollapse2D::Rules> {
    static constexpr const char* kName = "haylen.WaveFunctionCollapseRules2D";
    using Storage = haylen::procedural2d::WaveFunctionCollapse2D::Rules;
};

} // namespace haylen::lua

namespace haylen::lua::procedural2d {

haylen::procedural2d::CellularAutomaton2D::Options MapGenerators2DBinding::readCaves(lua_State* L, int index, std::span<const std::string_view> extra) {
    haylen::procedural2d::CellularAutomaton2D::Options options;
    if (lua_isnoneornil(L, index)) {
        return options;
    }

    luaL_checktype(L, index, LUA_TTABLE);
    const lua::Options fields(L, index, {kCaveFields, extra});
    fields.read("width", options.width);
    fields.read("height", options.height);
    fields.read("fillChance", options.fillChance);
    fields.read("steps", options.steps);
    fields.read("birthLimit", options.birthLimit);
    fields.read("survivalLimit", options.survivalLimit);
    fields.read("solidBorder", options.solidBorder);
    return options;
}

haylen::procedural2d::DrunkardWalk2D::Options MapGenerators2DBinding::readWalk(lua_State* L, int index, std::span<const std::string_view> extra) {
    haylen::procedural2d::DrunkardWalk2D::Options options;
    if (lua_isnoneornil(L, index)) {
        return options;
    }

    luaL_checktype(L, index, LUA_TTABLE);
    const lua::Options fields(L, index, {kWalkFields, extra});
    fields.read("width", options.width);
    fields.read("height", options.height);
    fields.read("coverage", options.coverage);
    fields.read("walkers", options.walkers);
    fields.read("maxSteps", options.maxSteps);
    return options;
}

haylen::procedural2d::Dungeon2D::Options MapGenerators2DBinding::readDungeon(lua_State* L, int index, std::span<const std::string_view> extra) {
    haylen::procedural2d::Dungeon2D::Options options;
    if (lua_isnoneornil(L, index)) {
        return options;
    }

    luaL_checktype(L, index, LUA_TTABLE);
    const lua::Options fields(L, index, {kDungeonFields, extra});
    fields.read("method", options.method);
    fields.read("width", options.width);
    fields.read("height", options.height);
    fields.read("minRoomSize", options.minRoomSize);
    fields.read("maxRoomSize", options.maxRoomSize);
    fields.read("minLeafSize", options.minLeafSize);
    fields.read("maxRooms", options.maxRooms);
    fields.read("roomAttempts", options.roomAttempts);
    fields.read("padding", options.padding);
    return options;
}

// Rules come from a sample grid, or from a tile count with `allow = {{first, second, 'right'}, ...}`. Weights list the tiles from tile 0 on.
haylen::procedural2d::WaveFunctionCollapse2D::Rules MapGenerators2DBinding::readRules(lua_State* L, int index, const lua::Options& fields) {
    std::optional<haylen::procedural2d::WaveFunctionCollapse2D::Rules> rules;
    if (lua_getfield(L, index, "sample") != LUA_TNIL) {
        haylen::procedural2d::WaveFunctionCollapse2D::Learning learning;
        fields.read("periodicSample", learning.periodic);
        rules.emplace(haylen::procedural2d::WaveFunctionCollapse2D::Rules::fromSample(lua::Userdata::check<haylen::spatial2d::CellGrid2D>(L, -1), learning));
    } else {
        std::size_t tiles = 0;
        fields.read("tiles", tiles);
        rules.emplace(tiles);
        if (lua_getfield(L, index, "allow") != LUA_TNIL) {
            lua::Table::requireType(L, "allow", LUA_TTABLE);
            const lua_Integer count = luaL_len(L, -1);
            for (lua_Integer pair = 1; pair <= count; ++pair) {
                lua_rawgeti(L, -1, pair);
                lua::Table::requireItemType(L, "allow", pair, LUA_TTABLE);
                lua_rawgeti(L, -1, 1);
                lua_rawgeti(L, -2, 2);
                lua_rawgeti(L, -3, 3);
                rules->allow(lua::Stack::read<std::size_t>(L, -3), lua::Stack::read<std::size_t>(L, -2), lua::Stack::read<haylen::procedural2d::Side2D>(L, -1));
                lua_pop(L, 4);
            }
        }

        lua_pop(L, 1);
    }

    lua_pop(L, 1);

    std::vector<float> weights;
    fields.read("weights", weights);

    for (std::size_t tile = 0; tile < weights.size(); ++tile) {
        rules->setWeight(tile, weights[tile]);
    }

    return std::move(*rules);
}

haylen::procedural2d::WaveFunctionCollapse2D::Options MapGenerators2DBinding::readCollapse(lua_State* L, int index, const lua::Options& fields) {
    haylen::procedural2d::WaveFunctionCollapse2D::Options options;
    fields.read("width", options.width);
    fields.read("height", options.height);
    fields.read("periodic", options.periodic);
    fields.read("attempts", options.attempts);
    if (lua_getfield(L, index, "fixed") != LUA_TNIL) {
        options.fixed = lua::Userdata::check<haylen::spatial2d::CellGrid2D>(L, -1);
    }

    lua_pop(L, 1);
    return options;
}

// Rooms and connections count from 1 like Lua lists.
void MapGenerators2DBinding::pushDungeon(lua_State* L, haylen::procedural2d::Dungeon2D::Result result) {
    lua_createtable(L, 0, 3);
    lua::Userdata::emplace<haylen::spatial2d::CellGrid2D>(L, std::move(result.grid));
    lua_setfield(L, -2, "grid");

    lua_createtable(L, static_cast<int>(result.rooms.size()), 0);
    for (std::size_t index = 0; index < result.rooms.size(); ++index) {
        const haylen::procedural2d::Dungeon2D::Room& room = result.rooms[index];
        lua_createtable(L, 0, 4);
        lua_pushinteger(L, room.x);
        lua_setfield(L, -2, "x");
        lua_pushinteger(L, room.y);
        lua_setfield(L, -2, "y");
        lua_pushinteger(L, room.width);
        lua_setfield(L, -2, "width");
        lua_pushinteger(L, room.height);
        lua_setfield(L, -2, "height");
        lua_rawseti(L, -2, static_cast<lua_Integer>(index + 1));
    }

    lua_setfield(L, -2, "rooms");

    lua_createtable(L, static_cast<int>(result.connections.size()), 0);
    for (std::size_t index = 0; index < result.connections.size(); ++index) {
        lua_createtable(L, 0, 2);
        lua_pushinteger(L, static_cast<lua_Integer>(result.connections[index].first) + 1);
        lua_setfield(L, -2, "first");
        lua_pushinteger(L, static_cast<lua_Integer>(result.connections[index].second) + 1);
        lua_setfield(L, -2, "second");
        lua_rawseti(L, -2, static_cast<lua_Integer>(index + 1));
    }

    lua_setfield(L, -2, "connections");
}

void MapGenerators2DBinding::pushCollapse(lua_State* L, std::optional<haylen::spatial2d::CellGrid2D> tiles) {
    if (!tiles) {
        lua_pushnil(L);
        return;
    }

    lua::Userdata::emplace<haylen::spatial2d::CellGrid2D>(L, std::move(*tiles));
}

int MapGenerators2DBinding::cellularAutomaton(lua_State* L) {
    const haylen::procedural2d::CellularAutomaton2D::Options options = readCaves(L, 1, {});
    haylen::math::Random local(0);
    lua::Userdata::emplace<haylen::spatial2d::CellGrid2D>(L, haylen::procedural2d::CellularAutomaton2D::generate(options, lua::math::MathBinding::readGenerator(L, 1, local)));
    return 1;
}

int MapGenerators2DBinding::cellularAutomatonAsync(lua_State* L) {
    const haylen::procedural2d::CellularAutomaton2D::Options options = readCaves(L, 1, lua::Promise::kTieOptions);
    haylen::math::Random local(0);
    haylen::math::Random random = lua::math::MathBinding::readGenerator(L, 1, local);
    // clang-format off
    return lua::AsyncJob::run(L, 1, "procedural2d.cellularAutomatonAsync", [options, random]() mutable {
        return haylen::procedural2d::CellularAutomaton2D::generate(options, random);
    }, [](lua_State* state, haylen::spatial2d::CellGrid2D grid) { lua::Userdata::emplace<haylen::spatial2d::CellGrid2D>(state, std::move(grid)); });
    // clang-format on
}

// Smooths any grid with `cellularAutomatonStep(grid[, {birthLimit = 5, survivalLimit = 4, solidBorder = true}])` and returns the smoothed grid.
int MapGenerators2DBinding::cellularAutomatonStep(lua_State* L) {
    const auto& grid = lua::Userdata::check<haylen::spatial2d::CellGrid2D>(L, 1);
    haylen::procedural2d::CellularAutomaton2D::Options options;
    if (!lua_isnoneornil(L, 2)) {
        luaL_checktype(L, 2, LUA_TTABLE);
        const lua::Options fields(L, 2, {kStepFields});
        fields.read("birthLimit", options.birthLimit);
        fields.read("survivalLimit", options.survivalLimit);
        fields.read("solidBorder", options.solidBorder);
    }

    lua::Userdata::emplace<haylen::spatial2d::CellGrid2D>(L, haylen::procedural2d::CellularAutomaton2D::step(grid, options));
    return 1;
}

int MapGenerators2DBinding::drunkardWalk(lua_State* L) {
    const haylen::procedural2d::DrunkardWalk2D::Options options = readWalk(L, 1, {});
    haylen::math::Random local(0);
    lua::Userdata::emplace<haylen::spatial2d::CellGrid2D>(L, haylen::procedural2d::DrunkardWalk2D::generate(options, lua::math::MathBinding::readGenerator(L, 1, local)));
    return 1;
}

int MapGenerators2DBinding::drunkardWalkAsync(lua_State* L) {
    const haylen::procedural2d::DrunkardWalk2D::Options options = readWalk(L, 1, lua::Promise::kTieOptions);
    haylen::math::Random local(0);
    haylen::math::Random random = lua::math::MathBinding::readGenerator(L, 1, local);
    // clang-format off
    return lua::AsyncJob::run(L, 1, "procedural2d.drunkardWalkAsync", [options, random]() mutable {
        return haylen::procedural2d::DrunkardWalk2D::generate(options, random);
    }, [](lua_State* state, haylen::spatial2d::CellGrid2D grid) { lua::Userdata::emplace<haylen::spatial2d::CellGrid2D>(state, std::move(grid)); });
    // clang-format on
}

int MapGenerators2DBinding::dungeon(lua_State* L) {
    const haylen::procedural2d::Dungeon2D::Options options = readDungeon(L, 1, {});
    haylen::math::Random local(0);
    pushDungeon(L, haylen::procedural2d::Dungeon2D::generate(options, lua::math::MathBinding::readGenerator(L, 1, local)));
    return 1;
}

int MapGenerators2DBinding::dungeonAsync(lua_State* L) {
    const haylen::procedural2d::Dungeon2D::Options options = readDungeon(L, 1, lua::Promise::kTieOptions);
    haylen::math::Random local(0);
    haylen::math::Random random = lua::math::MathBinding::readGenerator(L, 1, local);
    // clang-format off
    return lua::AsyncJob::run(L, 1, "procedural2d.dungeonAsync", [options, random]() mutable {
        return haylen::procedural2d::Dungeon2D::generate(options, random);
    }, [](lua_State* state, haylen::procedural2d::Dungeon2D::Result result) { pushDungeon(state, std::move(result)); });
    // clang-format on
}

// Generates a maze with `maze({width, height, algorithm = 'backtracker', seed, random})`.
int MapGenerators2DBinding::maze(lua_State* L) {
    luaL_checktype(L, 1, LUA_TTABLE);
    const lua::Options fields(L, 1, {kMazeFields});
    int width = 16;
    int height = 16;
    haylen::procedural2d::MazeAlgorithm2D algorithm = haylen::procedural2d::MazeAlgorithm2D::Backtracker;
    fields.read("width", width);
    fields.read("height", height);
    fields.read("algorithm", algorithm);
    haylen::math::Random local(0);
    lua::Userdata::emplace<haylen::procedural2d::Maze2D>(L, haylen::procedural2d::Maze2D::generate(width, height, algorithm, lua::math::MathBinding::readGenerator(L, 1, local)));
    return 1;
}

// Creates a maze with every wall closed with `newMaze(width, height)`.
int MapGenerators2DBinding::newMaze(lua_State* L) {
    const auto width = lua::Stack::read<int>(L, 1);
    const auto height = lua::Stack::read<int>(L, 2);
    lua::Userdata::emplace<haylen::procedural2d::Maze2D>(L, width, height);
    return 1;
}

int MapGenerators2DBinding::mazeAsync(lua_State* L) {
    luaL_checktype(L, 1, LUA_TTABLE);
    const lua::Options fields(L, 1, {kMazeFields, lua::Promise::kTieOptions});
    int width = 16;
    int height = 16;
    haylen::procedural2d::MazeAlgorithm2D algorithm = haylen::procedural2d::MazeAlgorithm2D::Backtracker;
    fields.read("width", width);
    fields.read("height", height);
    fields.read("algorithm", algorithm);
    haylen::math::Random local(0);
    haylen::math::Random random = lua::math::MathBinding::readGenerator(L, 1, local);
    // clang-format off
    return lua::AsyncJob::run(L, 1, "procedural2d.mazeAsync", [width, height, algorithm, random]() mutable {
        return haylen::procedural2d::Maze2D::generate(width, height, algorithm, random);
    }, [](lua_State* state, haylen::procedural2d::Maze2D result) { lua::Userdata::emplace<haylen::procedural2d::Maze2D>(state, std::move(result)); });
    // clang-format on
}

int MapGenerators2DBinding::waveFunctionCollapse(lua_State* L) {
    luaL_checktype(L, 1, LUA_TTABLE);
    const lua::Options fields(L, 1, {kCollapseFields});
    const haylen::procedural2d::WaveFunctionCollapse2D::Rules rules = readRules(L, 1, fields);
    const haylen::procedural2d::WaveFunctionCollapse2D::Options options = readCollapse(L, 1, fields);
    haylen::math::Random local(0);
    pushCollapse(L, haylen::procedural2d::WaveFunctionCollapse2D::generate(rules, options, lua::math::MathBinding::readGenerator(L, 1, local)));
    return 1;
}

int MapGenerators2DBinding::waveFunctionCollapseAsync(lua_State* L) {
    luaL_checktype(L, 1, LUA_TTABLE);
    const lua::Options fields(L, 1, {kCollapseFields, lua::Promise::kTieOptions});
    haylen::procedural2d::WaveFunctionCollapse2D::Rules rules = readRules(L, 1, fields);
    haylen::procedural2d::WaveFunctionCollapse2D::Options options = readCollapse(L, 1, fields);
    haylen::math::Random local(0);
    haylen::math::Random random = lua::math::MathBinding::readGenerator(L, 1, local);
    // clang-format off
    return lua::AsyncJob::run(L, 1, "procedural2d.waveFunctionCollapseAsync", [rules = std::move(rules), options = std::move(options), random]() mutable {
        return haylen::procedural2d::WaveFunctionCollapse2D::generate(rules, options, random);
    }, [](lua_State* state, std::optional<haylen::spatial2d::CellGrid2D> tiles) { pushCollapse(state, std::move(tiles)); });
    // clang-format on
}

// Reads the rules of `waveFunctionCollapse` into an object with `waveFunctionCollapseRules(options)`, to inspect them or check tile maps against them.
int MapGenerators2DBinding::newRules(lua_State* L) {
    luaL_checktype(L, 1, LUA_TTABLE);
    const lua::Options fields(L, 1, {kRulesFields});
    lua::Userdata::emplace<haylen::procedural2d::WaveFunctionCollapse2D::Rules>(L, readRules(L, 1, fields));
    return 1;
}

int MapGenerators2DBinding::rulesAllowed(lua_State* L) {
    const auto& rules = lua::Userdata::check<haylen::procedural2d::WaveFunctionCollapse2D::Rules>(L, 1);
    const auto first = lua::Stack::read<std::size_t>(L, 2);
    const auto second = lua::Stack::read<std::size_t>(L, 3);
    lua::Stack::push(L, rules.isAllowed(first, second, lua::Stack::read<haylen::procedural2d::Side2D>(L, 4)));
    return 1;
}

int MapGenerators2DBinding::rulesWeight(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<haylen::procedural2d::WaveFunctionCollapse2D::Rules>(L, 1).getWeight(lua::Stack::read<std::size_t>(L, 2)));
    return 1;
}

int MapGenerators2DBinding::rulesTileCount(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<haylen::procedural2d::WaveFunctionCollapse2D::Rules>(L, 1).getTileCount());
    return 1;
}

// Tells whether every pair of neighbors of a tile map follows the rules with `rules:valid(grid[, {periodic}])`.
int MapGenerators2DBinding::rulesValid(lua_State* L) {
    const auto& rules = lua::Userdata::check<haylen::procedural2d::WaveFunctionCollapse2D::Rules>(L, 1);
    const auto& tiles = lua::Userdata::check<haylen::spatial2d::CellGrid2D>(L, 2);
    haylen::procedural2d::WaveFunctionCollapse2D::CheckOptions options;
    if (const std::optional<lua::Options> fields = lua::Options::find(L, 3, {kCheckFields})) {
        fields->read("periodic", options.periodic);
    }

    lua::Stack::push(L, haylen::procedural2d::WaveFunctionCollapse2D::isValid(tiles, rules, options));
    return 1;
}

int MapGenerators2DBinding::mazeOpenings(lua_State* L) {
    const haylen::procedural2d::Maze2D::Openings openings = lua::Userdata::check<haylen::procedural2d::Maze2D>(L, 1).getOpenings(lua::Stack::read<int>(L, 2), lua::Stack::read<int>(L, 3));
    lua_createtable(L, 0, 4);
    lua_pushboolean(L, openings.right ? 1 : 0);
    lua_setfield(L, -2, "right");
    lua_pushboolean(L, openings.down ? 1 : 0);
    lua_setfield(L, -2, "down");
    lua_pushboolean(L, openings.left ? 1 : 0);
    lua_setfield(L, -2, "left");
    lua_pushboolean(L, openings.up ? 1 : 0);
    lua_setfield(L, -2, "up");
    return 1;
}

int MapGenerators2DBinding::mazeOpen(lua_State* L) {
    lua::Userdata::check<haylen::procedural2d::Maze2D>(L, 1).open(lua::Stack::read<int>(L, 2), lua::Stack::read<int>(L, 3), lua::Stack::read<haylen::procedural2d::Side2D>(L, 4));
    return 0;
}

int MapGenerators2DBinding::mazeToGrid(lua_State* L) {
    lua::Userdata::emplace<haylen::spatial2d::CellGrid2D>(L, lua::Userdata::check<haylen::procedural2d::Maze2D>(L, 1).toGrid());
    return 1;
}

int MapGenerators2DBinding::mazeWidth(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<haylen::procedural2d::Maze2D>(L, 1).getWidth());
    return 1;
}

int MapGenerators2DBinding::mazeHeight(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<haylen::procedural2d::Maze2D>(L, 1).getHeight());
    return 1;
}

int MapGenerators2DBinding::mazePassageCount(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<haylen::procedural2d::Maze2D>(L, 1).getPassageCount());
    return 1;
}

haylen::procedural2d::Autotile2D::Options MapGenerators2DBinding::readAutotile(lua_State* L, int index) {
    haylen::procedural2d::Autotile2D::Options options;
    if (const std::optional<lua::Options> fields = lua::Options::find(L, index, {kAutotileFields})) {
        fields->read("edgesMatch", options.edgesMatch);
    }

    return options;
}

int MapGenerators2DBinding::mask4(lua_State* L) {
    const auto& terrain = lua::Userdata::check<haylen::spatial2d::CellGrid2D>(L, 1);
    const haylen::spatial2d::Cell2D cell{lua::Stack::read<int>(L, 2), lua::Stack::read<int>(L, 3)};
    luaL_argcheck(L, terrain.contains(cell), 2, "the cell is outside the grid");
    lua::Stack::push(L, haylen::procedural2d::Autotile2D::getMask4(terrain, cell, readAutotile(L, 4)));
    return 1;
}

int MapGenerators2DBinding::mask8(lua_State* L) {
    const auto& terrain = lua::Userdata::check<haylen::spatial2d::CellGrid2D>(L, 1);
    const haylen::spatial2d::Cell2D cell{lua::Stack::read<int>(L, 2), lua::Stack::read<int>(L, 3)};
    luaL_argcheck(L, terrain.contains(cell), 2, "the cell is outside the grid");
    lua::Stack::push(L, haylen::procedural2d::Autotile2D::getMask8(terrain, cell, readAutotile(L, 4)));
    return 1;
}

int MapGenerators2DBinding::blobIndex(lua_State* L) {
    lua::Stack::push(L, haylen::procedural2d::Autotile2D::getBlobIndex(lua::Stack::read<std::uint8_t>(L, 1)));
    return 1;
}

int MapGenerators2DBinding::autotile4(lua_State* L) {
    const auto& terrain = lua::Userdata::check<haylen::spatial2d::CellGrid2D>(L, 1);
    lua::Userdata::emplace<haylen::spatial2d::CellGrid2D>(L, haylen::procedural2d::Autotile2D::apply4(terrain, lua::Stack::read<std::int32_t>(L, 2), readAutotile(L, 3)));
    return 1;
}

int MapGenerators2DBinding::autotile8(lua_State* L) {
    const auto& terrain = lua::Userdata::check<haylen::spatial2d::CellGrid2D>(L, 1);
    lua::Userdata::emplace<haylen::spatial2d::CellGrid2D>(L, haylen::procedural2d::Autotile2D::apply8(terrain, lua::Stack::read<std::int32_t>(L, 2), readAutotile(L, 3)));
    return 1;
}

// Picks Wang tiles with `autotileWang(colors, wangSet[, {seed}])`, where `wangSet` is a table of `haylen.tiled` tilesets with `kind` and `tiles = {{tileId, wangId}}`.
int MapGenerators2DBinding::autotileWang(lua_State* L) {
    const auto& colors = lua::Userdata::check<haylen::spatial2d::CellGrid2D>(L, 1);
    luaL_checktype(L, 2, LUA_TTABLE);
    haylen::procedural2d::Autotile2D::WangOptions options;
    if (const std::optional<lua::Options> fields = lua::Options::find(L, 3, {kWangFields})) {
        fields->read("seed", options.seed);
    }

    haylen::tiled::WangSet2D set;
    lua::Options::unchecked(L, 2).read("kind", set.kind);
    lua_getfield(L, 2, "tiles");
    lua::Table::requireType(L, "tiles", LUA_TTABLE);
    const lua_Integer count = luaL_len(L, -1);
    for (lua_Integer tile = 1; tile <= count; ++tile) {
        lua_rawgeti(L, -1, tile);
        haylen::tiled::WangSet2D::Tile& entry = set.tiles.emplace_back();
        const lua::Options tileFields = lua::Options::unchecked(L, -1);
        tileFields.read("tileId", entry.tileId);
        std::vector<std::uint8_t> wangId;
        tileFields.read("wangId", wangId);
        std::copy_n(wangId.begin(), std::min(wangId.size(), entry.wangId.size()), entry.wangId.begin());
        lua_pop(L, 1);
    }

    lua::Userdata::emplace<haylen::spatial2d::CellGrid2D>(L, haylen::procedural2d::Autotile2D::applyWang(colors, set, options));
    return 1;
}

void MapGenerators2DBinding::install(lua_State* L) {
    lua::ClassBuilder<haylen::procedural2d::Maze2D>(L).function("openings", &lua::Binding::native<&mazeOpenings>).function("open", &lua::Binding::native<&mazeOpen>).function("toGrid", &lua::Binding::native<&mazeToGrid>).property("width", &lua::Binding::native<&mazeWidth>).property("height", &lua::Binding::native<&mazeHeight>).property("passageCount", &lua::Binding::native<&mazePassageCount>).install();
    lua::ClassBuilder<haylen::procedural2d::WaveFunctionCollapse2D::Rules>(L).function("allowed", &lua::Binding::native<&rulesAllowed>).function("weight", &lua::Binding::native<&rulesWeight>).function("valid", &lua::Binding::native<&rulesValid>).property("tileCount", &lua::Binding::native<&rulesTileCount>).install();
}

void MapGenerators2DBinding::addFunctions(lua_State* L) {
    const auto functions = std::to_array<luaL_Reg>({
        {"cellularAutomaton", &lua::Binding::native<&cellularAutomaton>}, {"cellularAutomatonAsync", &lua::Binding::native<&cellularAutomatonAsync>}, {"cellularAutomatonStep", &lua::Binding::native<&cellularAutomatonStep>}, {"drunkardWalk", &lua::Binding::native<&drunkardWalk>}, {"drunkardWalkAsync", &lua::Binding::native<&drunkardWalkAsync>}, {"dungeon", &lua::Binding::native<&dungeon>}, {"dungeonAsync", &lua::Binding::native<&dungeonAsync>}, {"maze", &lua::Binding::native<&maze>}, {"mazeAsync", &lua::Binding::native<&mazeAsync>}, {"newMaze", &lua::Binding::native<&newMaze>}, {"waveFunctionCollapse", &lua::Binding::native<&waveFunctionCollapse>}, {"waveFunctionCollapseAsync", &lua::Binding::native<&waveFunctionCollapseAsync>}, {"waveFunctionCollapseRules", &lua::Binding::native<&newRules>}, {"mask4", &lua::Binding::native<&mask4>}, {"mask8", &lua::Binding::native<&mask8>}, {"blobIndex", &lua::Binding::native<&blobIndex>}, {"autotile4", &lua::Binding::native<&autotile4>}, {"autotile8", &lua::Binding::native<&autotile8>}, {"autotileWang", &lua::Binding::native<&autotileWang>}, {nullptr, nullptr},
    });
    luaL_setfuncs(L, functions.data(), 0);
}

} // namespace haylen::lua::procedural2d
