// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `3297f4fd4ba41599e5b94684491b86c8c0bd9ed2b1a526b47b7639345709f1cb`.
#pragma once

#include <array>
#include <cstddef>
#include <lua.hpp>
#include <span>

#include "haylen/2d/procedural/DungeonMethod2D.hpp"
#include "haylen/2d/procedural/Generators2DClient.hpp"
#include "haylen/2d/procedural/MazeAlgorithm2D.hpp"
#include "haylen/core/ContractStruct.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/Stack.hpp"

namespace haylen::lua::procedural2d {

// The client of the service `haylen.procedural2d.Generators2D` for scripts, a userdata whose methods call the functions of the object that the C++ layer handed over. Makes the grids of 2D maps. The cells of a grid that a call answers stay valid until the next call of the service.
class Generators2DClientBinding final {
  public:
    static constexpr const char* kMetatable = "haylen.procedural2d.Generators2D";

    // The methods of the client, which `lua::ContractClients::install` puts in its metatable.
    [[nodiscard]] static const luaL_Reg* getMethods() noexcept {
        static constexpr std::array<luaL_Reg, 7> methods{{
            {"generateCave", &generateCave},
            {"generateWalk", &generateWalk},
            {"generateDungeon", &generateDungeon},
            {"generateMaze", &generateMaze},
            {"collapse", &collapse},
            {"autotile", &autotile},
            {nullptr, nullptr},
        }};
        return methods.data();
    }

  private:
    static int generateCave(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::procedural2d::Generators2DClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto options = readProcedural2dGenerators2DCaveOptions(L, 2);
            const auto result = client.generateCave(options);
            pushProcedural2dGenerators2DGrid(L, result);
            return 1;
        });
        // clang-format on
    }

    static int generateWalk(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::procedural2d::Generators2DClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto options = readProcedural2dGenerators2DWalkOptions(L, 2);
            const auto result = client.generateWalk(options);
            pushProcedural2dGenerators2DGrid(L, result);
            return 1;
        });
        // clang-format on
    }

    static int generateDungeon(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::procedural2d::Generators2DClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto rooms = haylen::lua::ContractValues::readSink(L, 2, &pushCProcedural2dGenerators2DRoom, storage);
            const auto options = readProcedural2dGenerators2DDungeonOptions(L, 3);
            const auto result = client.generateDungeon(rooms, options);
            pushProcedural2dGenerators2DGrid(L, result);
            return 1;
        });
        // clang-format on
    }

    static int generateMaze(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::procedural2d::Generators2DClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto options = readProcedural2dGenerators2DMazeOptions(L, 2);
            const auto result = client.generateMaze(options);
            pushProcedural2dGenerators2DGrid(L, result);
            return 1;
        });
        // clang-format on
    }

    static int collapse(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::procedural2d::Generators2DClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto sample = readProcedural2dGenerators2DGrid(L, 2, storage);
            const auto options = readProcedural2dGenerators2DCollapseOptions(L, 3);
            const auto result = client.collapse(sample, options);
            pushProcedural2dGenerators2DGrid(L, result);
            return 1;
        });
        // clang-format on
    }

    static int autotile(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::procedural2d::Generators2DClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto terrain = readProcedural2dGenerators2DGrid(L, 2, storage);
            const auto options = readProcedural2dGenerators2DAutotileOptions(L, 3);
            const auto result = client.autotile(terrain, options);
            pushProcedural2dGenerators2DGrid(L, result);
            return 1;
        });
        // clang-format on
    }

    static void pushCProcedural2dGenerators2DRoom(lua_State* L, const void* value) {
        pushProcedural2dGenerators2DRoom(L, haylen::core::ContractStruct::read<haylen::procedural2d::Generators2DClient::Room>(value));
    }

    static void pushI32List(lua_State* L, std::span<const int32_t> items) {
        lua_createtable(L, static_cast<int>(items.size()), 0);
        for (std::size_t position = 0; position < items.size(); ++position) {
            haylen::lua::Stack::push(L, items[position]);
            lua_rawseti(L, -2, static_cast<lua_Integer>(position + 1));
        }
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

    static void pushProcedural2dGenerators2DRoom(lua_State* L, const haylen::procedural2d::Generators2DClient::Room& value) {
        lua_createtable(L, 0, 4);
        haylen::lua::Stack::push(L, value.x);
        lua_setfield(L, -2, "x");
        haylen::lua::Stack::push(L, value.y);
        lua_setfield(L, -2, "y");
        haylen::lua::Stack::push(L, value.width);
        lua_setfield(L, -2, "width");
        haylen::lua::Stack::push(L, value.height);
        lua_setfield(L, -2, "height");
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

    [[nodiscard]] static haylen::procedural2d::Generators2DClient::AutotileOptions readProcedural2dGenerators2DAutotileOptions(lua_State* L, int index) {
        haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::procedural2d::Generators2DClient::AutotileOptions result;
        haylen::lua::ContractValues::readField(L, table, "value", [&] { result.value = haylen::lua::Stack::read<std::int32_t>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "corners", [&] { result.corners = haylen::lua::Stack::read<bool>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "edgesMatch", [&] { result.edgesMatch = haylen::lua::Stack::read<bool>(L, -1); });
        return result;
    }

    [[nodiscard]] static haylen::procedural2d::Generators2DClient::CaveOptions readProcedural2dGenerators2DCaveOptions(lua_State* L, int index) {
        haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::procedural2d::Generators2DClient::CaveOptions result;
        haylen::lua::ContractValues::readField(L, table, "width", [&] { result.width = haylen::lua::Stack::read<std::int32_t>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "height", [&] { result.height = haylen::lua::Stack::read<std::int32_t>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "fillChance", [&] { result.fillChance = haylen::lua::Stack::read<float>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "steps", [&] { result.steps = haylen::lua::Stack::read<std::int32_t>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "birthLimit", [&] { result.birthLimit = haylen::lua::Stack::read<std::int32_t>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "survivalLimit", [&] { result.survivalLimit = haylen::lua::Stack::read<std::int32_t>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "solidBorder", [&] { result.solidBorder = haylen::lua::Stack::read<bool>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "seed", [&] { result.seed = haylen::lua::Stack::read<std::uint64_t>(L, -1); });
        return result;
    }

    [[nodiscard]] static haylen::procedural2d::Generators2DClient::CollapseOptions readProcedural2dGenerators2DCollapseOptions(lua_State* L, int index) {
        haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::procedural2d::Generators2DClient::CollapseOptions result;
        haylen::lua::ContractValues::readField(L, table, "width", [&] { result.width = haylen::lua::Stack::read<std::int32_t>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "height", [&] { result.height = haylen::lua::Stack::read<std::int32_t>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "periodic", [&] { result.periodic = haylen::lua::Stack::read<bool>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "attempts", [&] { result.attempts = haylen::lua::Stack::read<std::int32_t>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "seed", [&] { result.seed = haylen::lua::Stack::read<std::uint64_t>(L, -1); });
        return result;
    }

    [[nodiscard]] static haylen::procedural2d::Generators2DClient::DungeonOptions readProcedural2dGenerators2DDungeonOptions(lua_State* L, int index) {
        haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::procedural2d::Generators2DClient::DungeonOptions result;
        haylen::lua::ContractValues::readField(L, table, "method", [&] { result.method = haylen::lua::Stack::read<haylen::procedural2d::DungeonMethod2D>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "width", [&] { result.width = haylen::lua::Stack::read<std::int32_t>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "height", [&] { result.height = haylen::lua::Stack::read<std::int32_t>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "minimumRoomSize", [&] { result.minimumRoomSize = haylen::lua::Stack::read<std::int32_t>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "maximumRoomSize", [&] { result.maximumRoomSize = haylen::lua::Stack::read<std::int32_t>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "minimumLeafSize", [&] { result.minimumLeafSize = haylen::lua::Stack::read<std::int32_t>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "maximumRooms", [&] { result.maximumRooms = haylen::lua::Stack::read<std::int32_t>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "roomAttempts", [&] { result.roomAttempts = haylen::lua::Stack::read<std::int32_t>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "padding", [&] { result.padding = haylen::lua::Stack::read<std::int32_t>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "seed", [&] { result.seed = haylen::lua::Stack::read<std::uint64_t>(L, -1); });
        return result;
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

    [[nodiscard]] static haylen::procedural2d::Generators2DClient::MazeOptions readProcedural2dGenerators2DMazeOptions(lua_State* L, int index) {
        haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::procedural2d::Generators2DClient::MazeOptions result;
        haylen::lua::ContractValues::readField(L, table, "columns", [&] { result.columns = haylen::lua::Stack::read<std::int32_t>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "rows", [&] { result.rows = haylen::lua::Stack::read<std::int32_t>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "algorithm", [&] { result.algorithm = haylen::lua::Stack::read<haylen::procedural2d::MazeAlgorithm2D>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "seed", [&] { result.seed = haylen::lua::Stack::read<std::uint64_t>(L, -1); });
        return result;
    }

    [[nodiscard]] static haylen::procedural2d::Generators2DClient::WalkOptions readProcedural2dGenerators2DWalkOptions(lua_State* L, int index) {
        haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::procedural2d::Generators2DClient::WalkOptions result;
        haylen::lua::ContractValues::readField(L, table, "width", [&] { result.width = haylen::lua::Stack::read<std::int32_t>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "height", [&] { result.height = haylen::lua::Stack::read<std::int32_t>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "coverage", [&] { result.coverage = haylen::lua::Stack::read<float>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "walkers", [&] { result.walkers = haylen::lua::Stack::read<std::int32_t>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "maxSteps", [&] { result.maxSteps = haylen::lua::Stack::read<std::int32_t>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "seed", [&] { result.seed = haylen::lua::Stack::read<std::uint64_t>(L, -1); });
        return result;
    }
};

} // namespace haylen::lua::procedural2d
