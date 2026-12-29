// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `c553fd8b640db608ef206f2af437486831f457ae430531343ac2ced8dcbc1186`.
#pragma once

#include <cstddef>
#include <lua.hpp>
#include <span>
#include <string>
#include <string_view>

#include "haylen/2d/procedural/Generators2DClient.hpp"
#include "haylen/2d/procedural/Generators2DProvider.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/ScriptedProvider.hpp"
#include "haylen/lua/Stack.hpp"

namespace haylen::lua::procedural2d {

// The provider of the service `haylen.procedural2d.Generators2D` that a Lua table gives, calling the method of the table with the name of each function. Makes the grids of 2D maps. The cells of a grid that a call answers stay valid until the next call of the service.
class ScriptedGenerators2DProvider final : public haylen::procedural2d::Generators2DProvider, public haylen::lua::ScriptedProvider {
  public:
    ScriptedGenerators2DProvider() noexcept : ScriptedProvider(kName) {}

    static constexpr std::string_view kName = "haylen.procedural2d.Generators2D";

    [[nodiscard]] HaylenObject getProvidedObject() noexcept override {
        return getObject();
    }

    [[nodiscard]] HaylenObject* findProvidedInner() noexcept override {
        return &getInnerObject();
    }

    [[nodiscard]] std::string findMissing(lua_State* L, int index) const override {
        return nameMissing(L, index, {"generateCave", "generateWalk", "generateDungeon", "generateMaze", "collapse", "autotile"});
    }

    [[nodiscard]] haylen::procedural2d::Generators2DClient::Grid generateCave(const haylen::procedural2d::Generators2DClient::CaveOptions& options) override {
        results.clear();
        haylen::procedural2d::Generators2DClient::Grid result{};
        // clang-format off
        runMethod("generateCave", [&](lua_State* L) {
            pushProcedural2dGenerators2DCaveOptions(L, options);
            callMethod(L, 1, 1);
            result = readProcedural2dGenerators2DGrid(L, -1, results);
        });
        // clang-format on
        return result;
    }

    [[nodiscard]] haylen::procedural2d::Generators2DClient::Grid generateWalk(const haylen::procedural2d::Generators2DClient::WalkOptions& options) override {
        results.clear();
        haylen::procedural2d::Generators2DClient::Grid result{};
        // clang-format off
        runMethod("generateWalk", [&](lua_State* L) {
            pushProcedural2dGenerators2DWalkOptions(L, options);
            callMethod(L, 1, 1);
            result = readProcedural2dGenerators2DGrid(L, -1, results);
        });
        // clang-format on
        return result;
    }

    [[nodiscard]] haylen::procedural2d::Generators2DClient::Grid generateDungeon(HaylenSink rooms, const haylen::procedural2d::Generators2DClient::DungeonOptions& options) override {
        results.clear();
        haylen::lua::ContractValues::Lent lent;
        haylen::procedural2d::Generators2DClient::Grid result{};
        // clang-format off
        runMethod("generateDungeon", [&](lua_State* L) {
            haylen::lua::ContractValues::pushSink(L, rooms, &writeProcedural2dGenerators2DRoom, lent);
            pushProcedural2dGenerators2DDungeonOptions(L, options);
            callMethod(L, 2, 1);
            result = readProcedural2dGenerators2DGrid(L, -1, results);
        });
        // clang-format on
        return result;
    }

    [[nodiscard]] haylen::procedural2d::Generators2DClient::Grid generateMaze(const haylen::procedural2d::Generators2DClient::MazeOptions& options) override {
        results.clear();
        haylen::procedural2d::Generators2DClient::Grid result{};
        // clang-format off
        runMethod("generateMaze", [&](lua_State* L) {
            pushProcedural2dGenerators2DMazeOptions(L, options);
            callMethod(L, 1, 1);
            result = readProcedural2dGenerators2DGrid(L, -1, results);
        });
        // clang-format on
        return result;
    }

    [[nodiscard]] haylen::procedural2d::Generators2DClient::Grid collapse(const haylen::procedural2d::Generators2DClient::Grid& sample, const haylen::procedural2d::Generators2DClient::CollapseOptions& options) override {
        results.clear();
        haylen::procedural2d::Generators2DClient::Grid result{};
        // clang-format off
        runMethod("collapse", [&](lua_State* L) {
            pushProcedural2dGenerators2DGrid(L, sample);
            pushProcedural2dGenerators2DCollapseOptions(L, options);
            callMethod(L, 2, 1);
            result = readProcedural2dGenerators2DGrid(L, -1, results);
        });
        // clang-format on
        return result;
    }

    [[nodiscard]] haylen::procedural2d::Generators2DClient::Grid autotile(const haylen::procedural2d::Generators2DClient::Grid& terrain, const haylen::procedural2d::Generators2DClient::AutotileOptions& options) override {
        results.clear();
        haylen::procedural2d::Generators2DClient::Grid result{};
        // clang-format off
        runMethod("autotile", [&](lua_State* L) {
            pushProcedural2dGenerators2DGrid(L, terrain);
            pushProcedural2dGenerators2DAutotileOptions(L, options);
            callMethod(L, 2, 1);
            result = readProcedural2dGenerators2DGrid(L, -1, results);
        });
        // clang-format on
        return result;
    }

  private:
    static void pushI32List(lua_State* L, std::span<const int32_t> items) {
        lua_createtable(L, static_cast<int>(items.size()), 0);
        for (std::size_t position = 0; position < items.size(); ++position) {
            haylen::lua::Stack::push(L, items[position]);
            lua_rawseti(L, -2, static_cast<lua_Integer>(position + 1));
        }
    }

    static void pushProcedural2dGenerators2DAutotileOptions(lua_State* L, const haylen::procedural2d::Generators2DClient::AutotileOptions& value) {
        lua_createtable(L, 0, 3);
        haylen::lua::Stack::push(L, value.value);
        lua_setfield(L, -2, "value");
        haylen::lua::Stack::push(L, value.corners);
        lua_setfield(L, -2, "corners");
        haylen::lua::Stack::push(L, value.edgesMatch);
        lua_setfield(L, -2, "edgesMatch");
    }

    static void pushProcedural2dGenerators2DCaveOptions(lua_State* L, const haylen::procedural2d::Generators2DClient::CaveOptions& value) {
        lua_createtable(L, 0, 8);
        haylen::lua::Stack::push(L, value.width);
        lua_setfield(L, -2, "width");
        haylen::lua::Stack::push(L, value.height);
        lua_setfield(L, -2, "height");
        haylen::lua::Stack::push(L, value.fillChance);
        lua_setfield(L, -2, "fillChance");
        haylen::lua::Stack::push(L, value.steps);
        lua_setfield(L, -2, "steps");
        haylen::lua::Stack::push(L, value.birthLimit);
        lua_setfield(L, -2, "birthLimit");
        haylen::lua::Stack::push(L, value.survivalLimit);
        lua_setfield(L, -2, "survivalLimit");
        haylen::lua::Stack::push(L, value.solidBorder);
        lua_setfield(L, -2, "solidBorder");
        haylen::lua::Stack::push(L, value.seed);
        lua_setfield(L, -2, "seed");
    }

    static void pushProcedural2dGenerators2DCollapseOptions(lua_State* L, const haylen::procedural2d::Generators2DClient::CollapseOptions& value) {
        lua_createtable(L, 0, 5);
        haylen::lua::Stack::push(L, value.width);
        lua_setfield(L, -2, "width");
        haylen::lua::Stack::push(L, value.height);
        lua_setfield(L, -2, "height");
        haylen::lua::Stack::push(L, value.periodic);
        lua_setfield(L, -2, "periodic");
        haylen::lua::Stack::push(L, value.attempts);
        lua_setfield(L, -2, "attempts");
        haylen::lua::Stack::push(L, value.seed);
        lua_setfield(L, -2, "seed");
    }

    static void pushProcedural2dGenerators2DDungeonOptions(lua_State* L, const haylen::procedural2d::Generators2DClient::DungeonOptions& value) {
        lua_createtable(L, 0, 10);
        haylen::lua::Stack::push(L, value.method);
        lua_setfield(L, -2, "method");
        haylen::lua::Stack::push(L, value.width);
        lua_setfield(L, -2, "width");
        haylen::lua::Stack::push(L, value.height);
        lua_setfield(L, -2, "height");
        haylen::lua::Stack::push(L, value.minimumRoomSize);
        lua_setfield(L, -2, "minimumRoomSize");
        haylen::lua::Stack::push(L, value.maximumRoomSize);
        lua_setfield(L, -2, "maximumRoomSize");
        haylen::lua::Stack::push(L, value.minimumLeafSize);
        lua_setfield(L, -2, "minimumLeafSize");
        haylen::lua::Stack::push(L, value.maximumRooms);
        lua_setfield(L, -2, "maximumRooms");
        haylen::lua::Stack::push(L, value.roomAttempts);
        lua_setfield(L, -2, "roomAttempts");
        haylen::lua::Stack::push(L, value.padding);
        lua_setfield(L, -2, "padding");
        haylen::lua::Stack::push(L, value.seed);
        lua_setfield(L, -2, "seed");
    }

    static void pushProcedural2dGenerators2DGrid(lua_State* L, const haylen::procedural2d::Generators2DClient::Grid& value) {
        lua_createtable(L, 0, 3);
        haylen::lua::Stack::push(L, value.width);
        lua_setfield(L, -2, "width");
        haylen::lua::Stack::push(L, value.height);
        lua_setfield(L, -2, "height");
        pushI32List(L, value.cells);
        lua_setfield(L, -2, "cells");
    }

    static void pushProcedural2dGenerators2DMazeOptions(lua_State* L, const haylen::procedural2d::Generators2DClient::MazeOptions& value) {
        lua_createtable(L, 0, 4);
        haylen::lua::Stack::push(L, value.columns);
        lua_setfield(L, -2, "columns");
        haylen::lua::Stack::push(L, value.rows);
        lua_setfield(L, -2, "rows");
        haylen::lua::Stack::push(L, value.algorithm);
        lua_setfield(L, -2, "algorithm");
        haylen::lua::Stack::push(L, value.seed);
        lua_setfield(L, -2, "seed");
    }

    static void pushProcedural2dGenerators2DWalkOptions(lua_State* L, const haylen::procedural2d::Generators2DClient::WalkOptions& value) {
        lua_createtable(L, 0, 6);
        haylen::lua::Stack::push(L, value.width);
        lua_setfield(L, -2, "width");
        haylen::lua::Stack::push(L, value.height);
        lua_setfield(L, -2, "height");
        haylen::lua::Stack::push(L, value.coverage);
        lua_setfield(L, -2, "coverage");
        haylen::lua::Stack::push(L, value.walkers);
        lua_setfield(L, -2, "walkers");
        haylen::lua::Stack::push(L, value.maxSteps);
        lua_setfield(L, -2, "maxSteps");
        haylen::lua::Stack::push(L, value.seed);
        lua_setfield(L, -2, "seed");
    }

    [[nodiscard]] static std::span<const int32_t> readI32List(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        const auto count = static_cast<std::size_t>(luaL_len(L, table));
        const std::span<int32_t> items = storage.makeItems<int32_t>(count);
        for (std::size_t position = 0; position < count; ++position) {
            haylen::lua::ContractValues::readItem(L, table, position + 1, [&] { items[position] = haylen::lua::Stack::read<std::int32_t>(L, -1); });
        }
        return items;
    }

    [[nodiscard]] static haylen::procedural2d::Generators2DClient::Grid readProcedural2dGenerators2DGrid(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::procedural2d::Generators2DClient::Grid result;
        haylen::lua::ContractValues::readField(L, table, "width", [&] { result.width = haylen::lua::Stack::read<std::int32_t>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "height", [&] { result.height = haylen::lua::Stack::read<std::int32_t>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "cells", [&] { result.cells = readI32List(L, -1, storage); });
        return result;
    }

    [[nodiscard]] static haylen::procedural2d::Generators2DClient::Room readProcedural2dGenerators2DRoom(lua_State* L, int index) {
        haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::procedural2d::Generators2DClient::Room result;
        haylen::lua::ContractValues::readField(L, table, "x", [&] { result.x = haylen::lua::Stack::read<std::int32_t>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "y", [&] { result.y = haylen::lua::Stack::read<std::int32_t>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "width", [&] { result.width = haylen::lua::Stack::read<std::int32_t>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "height", [&] { result.height = haylen::lua::Stack::read<std::int32_t>(L, -1); });
        return result;
    }

    static void writeProcedural2dGenerators2DRoom(lua_State* L, int index, const HaylenSink& sink) {
        const haylen::procedural2d::Generators2DClient::Room value = readProcedural2dGenerators2DRoom(L, index);
        const HaylenProcedural2DGenerators2DRoom converted = haylen::procedural2d::Generators2DClient::Room::toC(value);
        sink.write(sink.user, &converted);
    }

    haylen::lua::ContractValues::Storage results;
};

} // namespace haylen::lua::procedural2d
