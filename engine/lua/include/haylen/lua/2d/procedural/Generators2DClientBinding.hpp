// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `c2c45312bfa3319dce92a116bf1d2af88b1a7d98d4759c14adb9cd8d79dd97bc`.
#pragma once

#include <array>
#include <cstddef>
#include <lua.hpp>
#include <span>

#include "haylen/2d/procedural/DungeonMethod.hpp"
#include "haylen/2d/procedural/Generators2DClient.hpp"
#include "haylen/2d/procedural/MazeAlgorithm.hpp"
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
        pushProcedural2dGenerators2DRoom(L, haylen::procedural2d::Generators2DClient::Room::fromC(*static_cast<const HaylenProcedural2DGenerators2DRoom*>(value)));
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
        luaL_checktype(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        const auto count = static_cast<std::size_t>(luaL_len(L, table));
        const std::span<int32_t> items = storage.makeItems<int32_t>(count);
        for (std::size_t position = 0; position < count; ++position) {
            lua_rawgeti(L, table, static_cast<lua_Integer>(position + 1));
            items[position] = haylen::lua::Stack::read<std::int32_t>(L, -1);
            lua_pop(L, 1);
        }
        return items;
    }

    [[nodiscard]] static haylen::procedural2d::Generators2DClient::AutotileOptions readProcedural2dGenerators2DAutotileOptions(lua_State* L, int index) {
        luaL_checktype(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::procedural2d::Generators2DClient::AutotileOptions result;
        lua_getfield(L, table, "value");
        if (!lua_isnil(L, -1)) {
            result.value = haylen::lua::Stack::read<std::int32_t>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "corners");
        if (!lua_isnil(L, -1)) {
            result.corners = haylen::lua::Stack::read<bool>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "edgesMatch");
        if (!lua_isnil(L, -1)) {
            result.edgesMatch = haylen::lua::Stack::read<bool>(L, -1);
        }
        lua_pop(L, 1);
        return result;
    }

    [[nodiscard]] static haylen::procedural2d::Generators2DClient::CaveOptions readProcedural2dGenerators2DCaveOptions(lua_State* L, int index) {
        luaL_checktype(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::procedural2d::Generators2DClient::CaveOptions result;
        lua_getfield(L, table, "width");
        if (!lua_isnil(L, -1)) {
            result.width = haylen::lua::Stack::read<std::int32_t>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "height");
        if (!lua_isnil(L, -1)) {
            result.height = haylen::lua::Stack::read<std::int32_t>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "fillChance");
        if (!lua_isnil(L, -1)) {
            result.fillChance = haylen::lua::Stack::read<float>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "steps");
        if (!lua_isnil(L, -1)) {
            result.steps = haylen::lua::Stack::read<std::int32_t>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "birthLimit");
        if (!lua_isnil(L, -1)) {
            result.birthLimit = haylen::lua::Stack::read<std::int32_t>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "survivalLimit");
        if (!lua_isnil(L, -1)) {
            result.survivalLimit = haylen::lua::Stack::read<std::int32_t>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "solidBorder");
        if (!lua_isnil(L, -1)) {
            result.solidBorder = haylen::lua::Stack::read<bool>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "seed");
        if (!lua_isnil(L, -1)) {
            result.seed = haylen::lua::Stack::read<std::uint64_t>(L, -1);
        }
        lua_pop(L, 1);
        return result;
    }

    [[nodiscard]] static haylen::procedural2d::Generators2DClient::CollapseOptions readProcedural2dGenerators2DCollapseOptions(lua_State* L, int index) {
        luaL_checktype(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::procedural2d::Generators2DClient::CollapseOptions result;
        lua_getfield(L, table, "width");
        if (!lua_isnil(L, -1)) {
            result.width = haylen::lua::Stack::read<std::int32_t>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "height");
        if (!lua_isnil(L, -1)) {
            result.height = haylen::lua::Stack::read<std::int32_t>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "periodic");
        if (!lua_isnil(L, -1)) {
            result.periodic = haylen::lua::Stack::read<bool>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "attempts");
        if (!lua_isnil(L, -1)) {
            result.attempts = haylen::lua::Stack::read<std::int32_t>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "seed");
        if (!lua_isnil(L, -1)) {
            result.seed = haylen::lua::Stack::read<std::uint64_t>(L, -1);
        }
        lua_pop(L, 1);
        return result;
    }

    [[nodiscard]] static haylen::procedural2d::Generators2DClient::DungeonOptions readProcedural2dGenerators2DDungeonOptions(lua_State* L, int index) {
        luaL_checktype(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::procedural2d::Generators2DClient::DungeonOptions result;
        lua_getfield(L, table, "method");
        if (!lua_isnil(L, -1)) {
            result.method = haylen::lua::Stack::read<haylen::procedural2d::DungeonMethod>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "width");
        if (!lua_isnil(L, -1)) {
            result.width = haylen::lua::Stack::read<std::int32_t>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "height");
        if (!lua_isnil(L, -1)) {
            result.height = haylen::lua::Stack::read<std::int32_t>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "minimumRoomSize");
        if (!lua_isnil(L, -1)) {
            result.minimumRoomSize = haylen::lua::Stack::read<std::int32_t>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "maximumRoomSize");
        if (!lua_isnil(L, -1)) {
            result.maximumRoomSize = haylen::lua::Stack::read<std::int32_t>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "minimumLeafSize");
        if (!lua_isnil(L, -1)) {
            result.minimumLeafSize = haylen::lua::Stack::read<std::int32_t>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "maximumRooms");
        if (!lua_isnil(L, -1)) {
            result.maximumRooms = haylen::lua::Stack::read<std::int32_t>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "roomAttempts");
        if (!lua_isnil(L, -1)) {
            result.roomAttempts = haylen::lua::Stack::read<std::int32_t>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "padding");
        if (!lua_isnil(L, -1)) {
            result.padding = haylen::lua::Stack::read<std::int32_t>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "seed");
        if (!lua_isnil(L, -1)) {
            result.seed = haylen::lua::Stack::read<std::uint64_t>(L, -1);
        }
        lua_pop(L, 1);
        return result;
    }

    [[nodiscard]] static haylen::procedural2d::Generators2DClient::Grid readProcedural2dGenerators2DGrid(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        luaL_checktype(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::procedural2d::Generators2DClient::Grid result;
        lua_getfield(L, table, "width");
        if (!lua_isnil(L, -1)) {
            result.width = haylen::lua::Stack::read<std::int32_t>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "height");
        if (!lua_isnil(L, -1)) {
            result.height = haylen::lua::Stack::read<std::int32_t>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "cells");
        if (!lua_isnil(L, -1)) {
            result.cells = readI32List(L, -1, storage);
        }
        lua_pop(L, 1);
        return result;
    }

    [[nodiscard]] static haylen::procedural2d::Generators2DClient::MazeOptions readProcedural2dGenerators2DMazeOptions(lua_State* L, int index) {
        luaL_checktype(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::procedural2d::Generators2DClient::MazeOptions result;
        lua_getfield(L, table, "columns");
        if (!lua_isnil(L, -1)) {
            result.columns = haylen::lua::Stack::read<std::int32_t>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "rows");
        if (!lua_isnil(L, -1)) {
            result.rows = haylen::lua::Stack::read<std::int32_t>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "algorithm");
        if (!lua_isnil(L, -1)) {
            result.algorithm = haylen::lua::Stack::read<haylen::procedural2d::MazeAlgorithm>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "seed");
        if (!lua_isnil(L, -1)) {
            result.seed = haylen::lua::Stack::read<std::uint64_t>(L, -1);
        }
        lua_pop(L, 1);
        return result;
    }

    [[nodiscard]] static haylen::procedural2d::Generators2DClient::WalkOptions readProcedural2dGenerators2DWalkOptions(lua_State* L, int index) {
        luaL_checktype(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::procedural2d::Generators2DClient::WalkOptions result;
        lua_getfield(L, table, "width");
        if (!lua_isnil(L, -1)) {
            result.width = haylen::lua::Stack::read<std::int32_t>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "height");
        if (!lua_isnil(L, -1)) {
            result.height = haylen::lua::Stack::read<std::int32_t>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "coverage");
        if (!lua_isnil(L, -1)) {
            result.coverage = haylen::lua::Stack::read<float>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "walkers");
        if (!lua_isnil(L, -1)) {
            result.walkers = haylen::lua::Stack::read<std::int32_t>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "maxSteps");
        if (!lua_isnil(L, -1)) {
            result.maxSteps = haylen::lua::Stack::read<std::int32_t>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "seed");
        if (!lua_isnil(L, -1)) {
            result.seed = haylen::lua::Stack::read<std::uint64_t>(L, -1);
        }
        lua_pop(L, 1);
        return result;
    }
};

} // namespace haylen::lua::procedural2d
