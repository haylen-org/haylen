#include "3d/procedural/WaveFunctionCollapse3DBinding.hpp"

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "3d/procedural/Procedural3DBinding.hpp"
#include "3d/procedural/TileGrid3DBinding.hpp"
#include "haylen/core/EnumNames.hpp"
#include "haylen/lua/AsyncJob.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ClassBuilder.hpp"
#include "haylen/lua/Promise.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/Table.hpp"
#include "haylen/lua/TypeConverter.hpp"
#include "haylen/lua/Userdata.hpp"
#include "haylen/math/Random.hpp"
#include "math/MathBinding.hpp"

namespace haylen::lua::procedural3d {

using haylen::procedural3d::TileGrid3D;

std::array<bool, 3> WaveFunctionCollapse3DBinding::readAxes(lua_State* L, int index) {
    if (!lua_istable(L, index)) {
        const bool repeats = lua::Stack::read<bool>(L, index);
        return {repeats, repeats, repeats};
    }

    const lua::Options fields(L, index, {kAxisFields});
    std::array<bool, 3> axes{};
    fields.read("x", axes[0]);
    fields.read("y", axes[1]);
    fields.read("z", axes[2]);
    return axes;
}

void WaveFunctionCollapse3DBinding::readAxes(lua_State* L, const lua::Options& fields, const char* field, std::array<bool, 3>& axes) {
    if (fields.push(field)) {
        axes = readAxes(L, lua_gettop(L));
        lua_pop(L, 1);
    }
}

void WaveFunctionCollapse3DBinding::readSides(lua_State* L, const lua::Options& fields, const char* field, std::array<std::string, WaveFunctionCollapse3D::kSides>& sides) {
    if (!fields.push(field)) {
        return;
    }

    lua::Table::requireType(L, field, LUA_TTABLE);
    const lua::Options names(L, lua_gettop(L), {kSideFields});
    for (std::size_t side = 0; side < sides.size(); ++side) {
        names.read(kSideFields[side].data(), sides[side]);
    }
    lua_pop(L, 1);
}

WaveFunctionCollapse3DBinding::WaveFunctionCollapse3D::Rules WaveFunctionCollapse3DBinding::RulesTable::start() const {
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

WaveFunctionCollapse3DBinding::WaveFunctionCollapse3D::Rules WaveFunctionCollapse3DBinding::RulesTable::build() const {
    WaveFunctionCollapse3D::Rules rules = start();
    for (const Pair& pair : allowed) {
        rules.allow(pair.first, pair.second, pair.direction, isTurned);
    }
    for (std::size_t tile = 0; tile < weights.size(); ++tile) {
        rules.setWeight(tile, weights[tile]);
    }

    return rules;
}

void WaveFunctionCollapse3DBinding::readTiles(lua_State* L, const lua::Options& fields, RulesTable& table) {
    // clang-format off
    Procedural3DBinding::readTables(L, fields, "tiles", [L, &table](int index) {
        const lua::Options item(L, index, {kTileFields});
        WaveFunctionCollapse3D::SidedTile& tile = table.set.tiles.emplace_back();
        item.read("turns", tile.turns);
        item.read("weight", tile.weight);
        readSides(L, item, "sides", tile.sides);
        table.hasNames = table.hasNames || lua_getfield(L, index, "sides") != LUA_TNIL;
        lua_settop(L, index);
    });
    Procedural3DBinding::readTables(L, fields, "connections", [L, &table](int index) {
        lua_rawgeti(L, index, 1);
        lua_rawgeti(L, index, 2);
        table.set.connections.emplace_back(lua::Stack::read<std::string>(L, -2), lua::Stack::read<std::string>(L, -1));
        lua_settop(L, index);
    });
    // clang-format on
    fields.read("oneSided", table.set.oneSided);
    fields.read("aligned", table.set.aligned);
}

// Reads the pairs `{first, second, direction, firstTurns, secondTurns}` of `allow`, whose turns are 0 when they are missing.
void WaveFunctionCollapse3DBinding::readPairs(lua_State* L, const lua::Options& fields, RulesTable& table) {
    // clang-format off
    Procedural3DBinding::readTables(L, fields, "allow", [L, &table](int index) {
        for (int item = 1; item <= 5; ++item) {
            lua_rawgeti(L, index, item);
        }
        const TileGrid3D::Tile first{lua::Stack::read<std::int32_t>(L, index + 1), static_cast<int>(luaL_optinteger(L, index + 4, 0) % TileGrid3D::kTurns)};
        const TileGrid3D::Tile second{lua::Stack::read<std::int32_t>(L, index + 2), static_cast<int>(luaL_optinteger(L, index + 5, 0) % TileGrid3D::kTurns)};
        table.allowed.push_back({first, second, lua::Stack::read<WaveFunctionCollapse3D::Direction>(L, index + 3)});
        lua_settop(L, index);
    });
    // clang-format on
}

WaveFunctionCollapse3DBinding::RulesTable WaveFunctionCollapse3DBinding::readRules(lua_State* L, const lua::Options& fields) {
    RulesTable table;
    if (fields.push("sample")) {
        table.sample = lua::Userdata::check<TileGrid3D>(L, -1);
        lua_pop(L, 1);
        fields.read("turns", table.turns);
        readAxes(L, fields, "periodicSample", table.periodicSample);
    } else {
        readTiles(L, fields, table);
    }

    fields.read("turned", table.isTurned);
    readPairs(L, fields, table);
    fields.read("weights", table.weights);
    return table;
}

WaveFunctionCollapse3DBinding::WaveFunctionCollapse3D::Options WaveFunctionCollapse3DBinding::readOptions(lua_State* L, const lua::Options& fields) {
    WaveFunctionCollapse3D::Options options;
    fields.read("width", options.width);
    fields.read("height", options.height);
    fields.read("depth", options.depth);
    fields.read("attempts", options.attempts);
    readAxes(L, fields, "periodic", options.periodic);
    readSides(L, fields, "border", options.border);
    if (fields.push("fixed")) {
        options.fixed = lua::Userdata::check<TileGrid3D>(L, -1);
        lua_pop(L, 1);
    }

    return options;
}

void WaveFunctionCollapse3DBinding::pushGrid(lua_State* L, const std::shared_ptr<TileGrid3D>& grid) {
    if (!grid) {
        lua_pushnil(L);
        return;
    }

    lua::Userdata::emplace<TileGrid3D>(L, grid);
}

// Fills a box with tiles with `waveFunctionCollapse(options)`, or returns `nil` when every attempt ran into a contradiction.
int WaveFunctionCollapse3DBinding::waveFunctionCollapse(lua_State* L) {
    luaL_checktype(L, 1, LUA_TTABLE);
    const lua::Options fields(L, 1, {kRulesFields, kFillFields});
    const WaveFunctionCollapse3D::Rules rules = readRules(L, fields).build();
    const WaveFunctionCollapse3D::Options options = readOptions(L, fields);
    haylen::math::Random local(0);
    std::optional<TileGrid3D> grid = WaveFunctionCollapse3D::generate(rules, options, lua::math::MathBinding::readGenerator(L, 1, local));
    pushGrid(L, grid ? std::make_shared<TileGrid3D>(std::move(*grid)) : nullptr);
    return 1;
}

int WaveFunctionCollapse3DBinding::waveFunctionCollapseAsync(lua_State* L) {
    luaL_checktype(L, 1, LUA_TTABLE);
    const lua::Options fields(L, 1, {kRulesFields, kFillFields, lua::Promise::kTieOptions});
    RulesTable rules = readRules(L, fields);
    WaveFunctionCollapse3D::Options options = readOptions(L, fields);
    haylen::math::Random local(0);
    haylen::math::Random random = lua::math::MathBinding::readGenerator(L, 1, local);
    // clang-format off
    return lua::AsyncJob::run(L, 1, "procedural3d.waveFunctionCollapseAsync", [rules = std::move(rules), options = std::move(options), random]() mutable {
        std::optional<TileGrid3D> grid = WaveFunctionCollapse3D::generate(rules.build(), options, random);
        return grid ? std::make_shared<TileGrid3D>(std::move(*grid)) : nullptr;
    }, &pushGrid);
    // clang-format on
}

// Reads the rules of `waveFunctionCollapse` into an object, to inspect them or check grids against them.
int WaveFunctionCollapse3DBinding::waveFunctionCollapseRules(lua_State* L) {
    luaL_checktype(L, 1, LUA_TTABLE);
    const lua::Options fields(L, 1, {kRulesFields});
    lua::Userdata::emplace<WaveFunctionCollapse3D::Rules>(L, readRules(L, fields).build());
    return 1;
}

// Tells whether a tile may sit beside another with `allowed(first, second, direction[, firstTurns, secondTurns])`.
int WaveFunctionCollapse3DBinding::allowed(lua_State* L) {
    const auto& rules = lua::Userdata::check<WaveFunctionCollapse3D::Rules>(L, 1);
    const TileGrid3D::Tile first{lua::Stack::read<std::int32_t>(L, 2), static_cast<int>(luaL_optinteger(L, 5, 0) % TileGrid3D::kTurns)};
    const TileGrid3D::Tile second{lua::Stack::read<std::int32_t>(L, 3), static_cast<int>(luaL_optinteger(L, 6, 0) % TileGrid3D::kTurns)};
    lua::Stack::push(L, rules.isAllowed(first, second, lua::Stack::read<WaveFunctionCollapse3D::Direction>(L, 4)));
    return 1;
}

int WaveFunctionCollapse3DBinding::weight(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<WaveFunctionCollapse3D::Rules>(L, 1).getWeight(lua::Stack::read<std::size_t>(L, 2)));
    return 1;
}

int WaveFunctionCollapse3DBinding::turns(lua_State* L) {
    lua_pushinteger(L, lua::Userdata::check<WaveFunctionCollapse3D::Rules>(L, 1).getTurns(lua::Stack::read<std::size_t>(L, 2)));
    return 1;
}

int WaveFunctionCollapse3DBinding::tileCount(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<WaveFunctionCollapse3D::Rules>(L, 1).getTileCount());
    return 1;
}

// Tells whether every pair of neighbors of a grid follows the rules with `rules:valid(grid[, periodic])`.
int WaveFunctionCollapse3DBinding::valid(lua_State* L) {
    const auto& rules = lua::Userdata::check<WaveFunctionCollapse3D::Rules>(L, 1);
    const TileGrid3D& grid = lua::Userdata::check<TileGrid3D>(L, 2);
    const std::array<bool, 3> periodic = lua_isnoneornil(L, 3) ? std::array<bool, 3>{} : readAxes(L, 3);
    lua::Stack::push(L, WaveFunctionCollapse3D::isValid(grid, rules, periodic));
    return 1;
}

void WaveFunctionCollapse3DBinding::addFunctions(lua_State* L) {
    const auto functions = std::to_array<luaL_Reg>({
        {"waveFunctionCollapse", &lua::Binding::native<&waveFunctionCollapse>},
        {"waveFunctionCollapseAsync", &lua::Binding::native<&waveFunctionCollapseAsync>},
        {"waveFunctionCollapseRules", &lua::Binding::native<&waveFunctionCollapseRules>},
        {nullptr, nullptr},
    });
    luaL_setfuncs(L, functions.data(), 0);
}

void WaveFunctionCollapse3DBinding::install(lua_State* L) {
    lua::ClassBuilder<WaveFunctionCollapse3D::Rules>(L).function("allowed", &lua::Binding::native<&allowed>).function("weight", &lua::Binding::native<&weight>).function("turns", &lua::Binding::native<&turns>).function("valid", &lua::Binding::native<&valid>).property("tileCount", &lua::Binding::native<&tileCount>).install();
}

} // namespace haylen::lua::procedural3d
