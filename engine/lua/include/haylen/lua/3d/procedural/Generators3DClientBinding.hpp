// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `d85b0fd489e547e99d0d731011c0ab9c69ad288bc0e0249538ab5e1f94a860f3`.
#pragma once

#include <array>
#include <cstddef>
#include <lua.hpp>
#include <span>

#include "haylen/3d/procedural/Generators3DClient.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/Stack.hpp"

namespace haylen::lua::procedural3d {

// The client of the service `haylen.procedural3d.Generators3D` for scripts, a userdata whose methods call the functions of the object that the C++ layer handed over. The generators of 3D worlds that make no mesh: ground that rain and slides wear, boxes of tiles that fit together and boxes of blocks. The work runs on the workers of the task pool, and each call answers once through its callback on the frame thread, unless its owner ended before. The same options and the same seed make the same world on every platform.
class Generators3DClientBinding final {
  public:
    static constexpr const char* kMetatable = "haylen.procedural3d.Generators3D";

    // The methods of the client, which `lua::ContractClients::install` puts in its metatable.
    [[nodiscard]] static const luaL_Reg* getMethods() noexcept {
        static constexpr std::array<luaL_Reg, 4> methods{{
            {"erode", &erode},
            {"collapseTiles", &collapseTiles},
            {"fillBlocks", &fillBlocks},
            {nullptr, nullptr},
        }};
        return methods.data();
    }

  private:
    static int erode(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::procedural3d::Generators3DClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto ground = readProcedural3dGenerators3DHeights(L, 2, storage);
            const auto options = readProcedural3dGenerators3DErosionOptions(L, 3);
            const auto owner = haylen::lua::ContractValues::readOwner(L, 4);
            const auto eroded = haylen::lua::ContractValues::readCallback(L, 5, &pushCProcedural3dGenerators3DEroded);
            client.erode(ground, options, owner, eroded);
            return 0;
        });
        // clang-format on
    }

    static int collapseTiles(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::procedural3d::Generators3DClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto rules = readProcedural3dGenerators3DTileRules(L, 2, storage);
            const auto options = readProcedural3dGenerators3DCollapseOptions(L, 3, storage);
            const auto owner = haylen::lua::ContractValues::readOwner(L, 4);
            const auto collapsed = haylen::lua::ContractValues::readCallback(L, 5, &pushCProcedural3dGenerators3DCollapsed);
            client.collapseTiles(rules, options, owner, collapsed);
            return 0;
        });
        // clang-format on
    }

    static int fillBlocks(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::procedural3d::Generators3DClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto ground = readProcedural3dGenerators3DHeights(L, 2, storage);
            const auto options = readProcedural3dGenerators3DBlockOptions(L, 3, storage);
            const auto owner = haylen::lua::ContractValues::readOwner(L, 4);
            const auto filled = haylen::lua::ContractValues::readCallback(L, 5, &pushCProcedural3dGenerators3DFilled);
            client.fillBlocks(ground, options, owner, filled);
            return 0;
        });
        // clang-format on
    }

    static void pushCProcedural3dGenerators3DCollapsed(lua_State* L, const void* value) {
        pushProcedural3dGenerators3DCollapsed(L, haylen::procedural3d::Generators3DClient::Collapsed::fromC(*static_cast<const HaylenProcedural3DGenerators3DCollapsed*>(value)));
    }

    static void pushCProcedural3dGenerators3DEroded(lua_State* L, const void* value) {
        pushProcedural3dGenerators3DEroded(L, haylen::procedural3d::Generators3DClient::Eroded::fromC(*static_cast<const HaylenProcedural3DGenerators3DEroded*>(value)));
    }

    static void pushCProcedural3dGenerators3DFilled(lua_State* L, const void* value) {
        pushProcedural3dGenerators3DFilled(L, haylen::procedural3d::Generators3DClient::Filled::fromC(*static_cast<const HaylenProcedural3DGenerators3DFilled*>(value)));
    }

    static void pushF32List(lua_State* L, std::span<const float> items) {
        lua_createtable(L, static_cast<int>(items.size()), 0);
        for (std::size_t position = 0; position < items.size(); ++position) {
            haylen::lua::Stack::push(L, items[position]);
            lua_rawseti(L, -2, static_cast<lua_Integer>(position + 1));
        }
    }

    static void pushI32List(lua_State* L, std::span<const int32_t> items) {
        lua_createtable(L, static_cast<int>(items.size()), 0);
        for (std::size_t position = 0; position < items.size(); ++position) {
            haylen::lua::Stack::push(L, items[position]);
            lua_rawseti(L, -2, static_cast<lua_Integer>(position + 1));
        }
    }

    static void pushProcedural3dGenerators3DBlocks(lua_State* L, const haylen::procedural3d::Generators3DClient::Blocks& value) {
        lua_createtable(L, 0, 4);
        haylen::lua::Stack::push(L, value.width);
        lua_setfield(L, -2, "width");
        haylen::lua::Stack::push(L, value.height);
        lua_setfield(L, -2, "height");
        haylen::lua::Stack::push(L, value.depth);
        lua_setfield(L, -2, "depth");
        pushI32List(L, value.blocks);
        lua_setfield(L, -2, "blocks");
    }

    static void pushProcedural3dGenerators3DCollapsed(lua_State* L, const haylen::procedural3d::Generators3DClient::Collapsed& value) {
        lua_createtable(L, 0, 3);
        haylen::lua::Stack::push(L, value.outcome);
        lua_setfield(L, -2, "outcome");
        pushProcedural3dGenerators3DTileGrid(L, value.grid);
        lua_setfield(L, -2, "grid");
        haylen::lua::Stack::push(L, value.message);
        lua_setfield(L, -2, "message");
    }

    static void pushProcedural3dGenerators3DEroded(lua_State* L, const haylen::procedural3d::Generators3DClient::Eroded& value) {
        lua_createtable(L, 0, 5);
        haylen::lua::Stack::push(L, value.outcome);
        lua_setfield(L, -2, "outcome");
        pushF32List(L, value.heights);
        lua_setfield(L, -2, "heights");
        pushF32List(L, value.worn);
        lua_setfield(L, -2, "worn");
        pushF32List(L, value.settled);
        lua_setfield(L, -2, "settled");
        haylen::lua::Stack::push(L, value.message);
        lua_setfield(L, -2, "message");
    }

    static void pushProcedural3dGenerators3DFilled(lua_State* L, const haylen::procedural3d::Generators3DClient::Filled& value) {
        lua_createtable(L, 0, 3);
        haylen::lua::Stack::push(L, value.outcome);
        lua_setfield(L, -2, "outcome");
        pushProcedural3dGenerators3DBlocks(L, value.blocks);
        lua_setfield(L, -2, "blocks");
        haylen::lua::Stack::push(L, value.message);
        lua_setfield(L, -2, "message");
    }

    static void pushProcedural3dGenerators3DTileGrid(lua_State* L, const haylen::procedural3d::Generators3DClient::TileGrid& value) {
        lua_createtable(L, 0, 5);
        haylen::lua::Stack::push(L, value.width);
        lua_setfield(L, -2, "width");
        haylen::lua::Stack::push(L, value.height);
        lua_setfield(L, -2, "height");
        haylen::lua::Stack::push(L, value.depth);
        lua_setfield(L, -2, "depth");
        pushI32List(L, value.tiles);
        lua_setfield(L, -2, "tiles");
        pushI32List(L, value.turns);
        lua_setfield(L, -2, "turns");
    }

    [[nodiscard]] static std::span<const float> readF32List(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        const auto count = static_cast<std::size_t>(luaL_len(L, table));
        const std::span<float> items = storage.makeItems<float>(count);
        for (std::size_t position = 0; position < count; ++position) {
            haylen::lua::ContractValues::readItem(L, table, position + 1, [&] { items[position] = haylen::lua::Stack::read<float>(L, -1); });
        }
        return items;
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

    [[nodiscard]] static haylen::procedural3d::Generators3DClient::Axes readProcedural3dGenerators3DAxes(lua_State* L, int index) {
        haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::procedural3d::Generators3DClient::Axes result;
        haylen::lua::ContractValues::readField(L, table, "x", [&] { result.x = haylen::lua::Stack::read<bool>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "y", [&] { result.y = haylen::lua::Stack::read<bool>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "z", [&] { result.z = haylen::lua::Stack::read<bool>(L, -1); });
        return result;
    }

    [[nodiscard]] static haylen::procedural3d::Generators3DClient::BlockOptions readProcedural3dGenerators3DBlockOptions(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::procedural3d::Generators3DClient::BlockOptions result;
        haylen::lua::ContractValues::readField(L, table, "x", [&] { result.x = haylen::lua::Stack::read<std::int32_t>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "y", [&] { result.y = haylen::lua::Stack::read<std::int32_t>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "z", [&] { result.z = haylen::lua::Stack::read<std::int32_t>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "height", [&] { result.height = haylen::lua::Stack::read<std::int32_t>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "layers", [&] { result.layers = readProcedural3dGenerators3DLayerList(L, -1, storage); });
        haylen::lua::ContractValues::readField(L, table, "veins", [&] { result.veins = readProcedural3dGenerators3DVeinsList(L, -1, storage); });
        return result;
    }

    [[nodiscard]] static haylen::procedural3d::Generators3DClient::CollapseOptions readProcedural3dGenerators3DCollapseOptions(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::procedural3d::Generators3DClient::CollapseOptions result;
        haylen::lua::ContractValues::readField(L, table, "width", [&] { result.width = haylen::lua::Stack::read<std::int32_t>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "height", [&] { result.height = haylen::lua::Stack::read<std::int32_t>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "depth", [&] { result.depth = haylen::lua::Stack::read<std::int32_t>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "periodic", [&] { result.periodic = readProcedural3dGenerators3DAxes(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "border", [&] { result.border = readProcedural3dGenerators3DSides(L, -1, storage); });
        haylen::lua::ContractValues::readField(L, table, "fixed", [&] { result.fixed = readProcedural3dGenerators3DTileGrid(L, -1, storage); });
        haylen::lua::ContractValues::readField(L, table, "attempts", [&] { result.attempts = haylen::lua::Stack::read<std::int32_t>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "seed", [&] { result.seed = haylen::lua::Stack::read<std::uint64_t>(L, -1); });
        return result;
    }

    [[nodiscard]] static haylen::procedural3d::Generators3DClient::Connection readProcedural3dGenerators3DConnection(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::procedural3d::Generators3DClient::Connection result;
        haylen::lua::ContractValues::readField(L, table, "first", [&] { result.first = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, -1)); });
        haylen::lua::ContractValues::readField(L, table, "second", [&] { result.second = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, -1)); });
        return result;
    }

    [[nodiscard]] static std::span<const HaylenProcedural3DGenerators3DConnection> readProcedural3dGenerators3DConnectionList(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        const auto count = static_cast<std::size_t>(luaL_len(L, table));
        const std::span<HaylenProcedural3DGenerators3DConnection> items = storage.makeItems<HaylenProcedural3DGenerators3DConnection>(count);
        const std::span<haylen::procedural3d::Generators3DClient::Connection> values = storage.makeItems<haylen::procedural3d::Generators3DClient::Connection>(count);
        for (std::size_t position = 0; position < count; ++position) {
            haylen::lua::ContractValues::readItem(L, table, position + 1, [&] { values[position] = readProcedural3dGenerators3DConnection(L, -1, storage); });
            items[position] = haylen::procedural3d::Generators3DClient::Connection::toC(values[position]);
        }
        return items;
    }

    [[nodiscard]] static haylen::procedural3d::Generators3DClient::ErosionOptions readProcedural3dGenerators3DErosionOptions(lua_State* L, int index) {
        haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::procedural3d::Generators3DClient::ErosionOptions result;
        haylen::lua::ContractValues::readField(L, table, "rain", [&] { result.rain = readProcedural3dGenerators3DRain(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "slides", [&] { result.slides = readProcedural3dGenerators3DSlides(L, -1); });
        return result;
    }

    [[nodiscard]] static haylen::procedural3d::Generators3DClient::Heights readProcedural3dGenerators3DHeights(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::procedural3d::Generators3DClient::Heights result;
        haylen::lua::ContractValues::readField(L, table, "width", [&] { result.width = haylen::lua::Stack::read<std::int32_t>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "depth", [&] { result.depth = haylen::lua::Stack::read<std::int32_t>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "spacing", [&] { result.spacing = haylen::lua::Stack::read<float>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "heights", [&] { result.heights = readF32List(L, -1, storage); });
        return result;
    }

    [[nodiscard]] static haylen::procedural3d::Generators3DClient::Layer readProcedural3dGenerators3DLayer(lua_State* L, int index) {
        haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::procedural3d::Generators3DClient::Layer result;
        haylen::lua::ContractValues::readField(L, table, "block", [&] { result.block = haylen::lua::Stack::read<std::int32_t>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "thickness", [&] { result.thickness = haylen::lua::Stack::read<std::int32_t>(L, -1); });
        return result;
    }

    [[nodiscard]] static std::span<const HaylenProcedural3DGenerators3DLayer> readProcedural3dGenerators3DLayerList(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        const auto count = static_cast<std::size_t>(luaL_len(L, table));
        const std::span<HaylenProcedural3DGenerators3DLayer> items = storage.makeItems<HaylenProcedural3DGenerators3DLayer>(count);
        const std::span<haylen::procedural3d::Generators3DClient::Layer> values = storage.makeItems<haylen::procedural3d::Generators3DClient::Layer>(count);
        for (std::size_t position = 0; position < count; ++position) {
            haylen::lua::ContractValues::readItem(L, table, position + 1, [&] { values[position] = readProcedural3dGenerators3DLayer(L, -1); });
            items[position] = haylen::procedural3d::Generators3DClient::Layer::toC(values[position]);
        }
        return items;
    }

    [[nodiscard]] static haylen::procedural3d::Generators3DClient::Noise readProcedural3dGenerators3DNoise(lua_State* L, int index) {
        haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::procedural3d::Generators3DClient::Noise result;
        haylen::lua::ContractValues::readField(L, table, "seed", [&] { result.seed = haylen::lua::Stack::read<std::uint64_t>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "frequency", [&] { result.frequency = haylen::lua::Stack::read<float>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "basis", [&] { result.basis = haylen::lua::Stack::read<haylen::procedural3d::Generators3DClient::NoiseBasis>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "fractal", [&] { result.fractal = haylen::lua::Stack::read<haylen::procedural3d::Generators3DClient::NoiseFractal>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "octaves", [&] { result.octaves = haylen::lua::Stack::read<std::int32_t>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "lacunarity", [&] { result.lacunarity = haylen::lua::Stack::read<float>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "gain", [&] { result.gain = haylen::lua::Stack::read<float>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "pingPongStrength", [&] { result.pingPongStrength = haylen::lua::Stack::read<float>(L, -1); });
        return result;
    }

    [[nodiscard]] static haylen::procedural3d::Generators3DClient::Pair readProcedural3dGenerators3DPair(lua_State* L, int index) {
        haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::procedural3d::Generators3DClient::Pair result;
        haylen::lua::ContractValues::readField(L, table, "first", [&] { result.first = haylen::lua::Stack::read<std::int32_t>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "firstTurns", [&] { result.firstTurns = haylen::lua::Stack::read<std::int32_t>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "second", [&] { result.second = haylen::lua::Stack::read<std::int32_t>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "secondTurns", [&] { result.secondTurns = haylen::lua::Stack::read<std::int32_t>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "direction", [&] { result.direction = haylen::lua::Stack::read<haylen::procedural3d::Generators3DClient::Direction>(L, -1); });
        return result;
    }

    [[nodiscard]] static std::span<const HaylenProcedural3DGenerators3DPair> readProcedural3dGenerators3DPairList(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        const auto count = static_cast<std::size_t>(luaL_len(L, table));
        const std::span<HaylenProcedural3DGenerators3DPair> items = storage.makeItems<HaylenProcedural3DGenerators3DPair>(count);
        const std::span<haylen::procedural3d::Generators3DClient::Pair> values = storage.makeItems<haylen::procedural3d::Generators3DClient::Pair>(count);
        for (std::size_t position = 0; position < count; ++position) {
            haylen::lua::ContractValues::readItem(L, table, position + 1, [&] { values[position] = readProcedural3dGenerators3DPair(L, -1); });
            items[position] = haylen::procedural3d::Generators3DClient::Pair::toC(values[position]);
        }
        return items;
    }

    [[nodiscard]] static haylen::procedural3d::Generators3DClient::Rain readProcedural3dGenerators3DRain(lua_State* L, int index) {
        haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::procedural3d::Generators3DClient::Rain result;
        haylen::lua::ContractValues::readField(L, table, "seed", [&] { result.seed = haylen::lua::Stack::read<std::uint64_t>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "drops", [&] { result.drops = haylen::lua::Stack::read<std::int32_t>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "steps", [&] { result.steps = haylen::lua::Stack::read<std::int32_t>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "inertia", [&] { result.inertia = haylen::lua::Stack::read<float>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "capacity", [&] { result.capacity = haylen::lua::Stack::read<float>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "erosion", [&] { result.erosion = haylen::lua::Stack::read<float>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "deposition", [&] { result.deposition = haylen::lua::Stack::read<float>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "gravity", [&] { result.gravity = haylen::lua::Stack::read<float>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "radius", [&] { result.radius = haylen::lua::Stack::read<std::int32_t>(L, -1); });
        return result;
    }

    [[nodiscard]] static haylen::procedural3d::Generators3DClient::Sides readProcedural3dGenerators3DSides(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::procedural3d::Generators3DClient::Sides result;
        haylen::lua::ContractValues::readField(L, table, "right", [&] { result.right = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, -1)); });
        haylen::lua::ContractValues::readField(L, table, "up", [&] { result.up = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, -1)); });
        haylen::lua::ContractValues::readField(L, table, "back", [&] { result.back = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, -1)); });
        haylen::lua::ContractValues::readField(L, table, "left", [&] { result.left = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, -1)); });
        haylen::lua::ContractValues::readField(L, table, "down", [&] { result.down = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, -1)); });
        haylen::lua::ContractValues::readField(L, table, "forward", [&] { result.forward = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, -1)); });
        return result;
    }

    [[nodiscard]] static haylen::procedural3d::Generators3DClient::Slides readProcedural3dGenerators3DSlides(lua_State* L, int index) {
        haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::procedural3d::Generators3DClient::Slides result;
        haylen::lua::ContractValues::readField(L, table, "passes", [&] { result.passes = haylen::lua::Stack::read<std::int32_t>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "restAngle", [&] { result.restAngle = haylen::lua::Stack::read<float>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "rate", [&] { result.rate = haylen::lua::Stack::read<float>(L, -1); });
        return result;
    }

    [[nodiscard]] static haylen::procedural3d::Generators3DClient::Tile readProcedural3dGenerators3DTile(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::procedural3d::Generators3DClient::Tile result;
        haylen::lua::ContractValues::readField(L, table, "sides", [&] { result.sides = readProcedural3dGenerators3DSides(L, -1, storage); });
        haylen::lua::ContractValues::readField(L, table, "turns", [&] { result.turns = haylen::lua::Stack::read<std::int32_t>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "weight", [&] { result.weight = haylen::lua::Stack::read<float>(L, -1); });
        return result;
    }

    [[nodiscard]] static haylen::procedural3d::Generators3DClient::TileGrid readProcedural3dGenerators3DTileGrid(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::procedural3d::Generators3DClient::TileGrid result;
        haylen::lua::ContractValues::readField(L, table, "width", [&] { result.width = haylen::lua::Stack::read<std::int32_t>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "height", [&] { result.height = haylen::lua::Stack::read<std::int32_t>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "depth", [&] { result.depth = haylen::lua::Stack::read<std::int32_t>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "tiles", [&] { result.tiles = readI32List(L, -1, storage); });
        haylen::lua::ContractValues::readField(L, table, "turns", [&] { result.turns = readI32List(L, -1, storage); });
        return result;
    }

    [[nodiscard]] static std::span<const HaylenProcedural3DGenerators3DTile> readProcedural3dGenerators3DTileList(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        const auto count = static_cast<std::size_t>(luaL_len(L, table));
        const std::span<HaylenProcedural3DGenerators3DTile> items = storage.makeItems<HaylenProcedural3DGenerators3DTile>(count);
        const std::span<haylen::procedural3d::Generators3DClient::Tile> values = storage.makeItems<haylen::procedural3d::Generators3DClient::Tile>(count);
        for (std::size_t position = 0; position < count; ++position) {
            haylen::lua::ContractValues::readItem(L, table, position + 1, [&] { values[position] = readProcedural3dGenerators3DTile(L, -1, storage); });
            items[position] = haylen::procedural3d::Generators3DClient::Tile::toC(values[position]);
        }
        return items;
    }

    [[nodiscard]] static haylen::procedural3d::Generators3DClient::TileRules readProcedural3dGenerators3DTileRules(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::procedural3d::Generators3DClient::TileRules result;
        haylen::lua::ContractValues::readField(L, table, "tiles", [&] { result.tiles = readProcedural3dGenerators3DTileList(L, -1, storage); });
        haylen::lua::ContractValues::readField(L, table, "connections", [&] { result.connections = readProcedural3dGenerators3DConnectionList(L, -1, storage); });
        haylen::lua::ContractValues::readField(L, table, "oneSided", [&] { result.oneSided = readStringList(L, -1, storage); });
        haylen::lua::ContractValues::readField(L, table, "aligned", [&] { result.aligned = readStringList(L, -1, storage); });
        haylen::lua::ContractValues::readField(L, table, "sample", [&] { result.sample = readProcedural3dGenerators3DTileGrid(L, -1, storage); });
        haylen::lua::ContractValues::readField(L, table, "sampleTurns", [&] { result.sampleTurns = readI32List(L, -1, storage); });
        haylen::lua::ContractValues::readField(L, table, "weights", [&] { result.weights = readF32List(L, -1, storage); });
        haylen::lua::ContractValues::readField(L, table, "periodicSample", [&] { result.periodicSample = readProcedural3dGenerators3DAxes(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "turned", [&] { result.turned = haylen::lua::Stack::read<bool>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "pairs", [&] { result.pairs = readProcedural3dGenerators3DPairList(L, -1, storage); });
        return result;
    }

    [[nodiscard]] static haylen::procedural3d::Generators3DClient::Veins readProcedural3dGenerators3DVeins(lua_State* L, int index) {
        haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::procedural3d::Generators3DClient::Veins result;
        haylen::lua::ContractValues::readField(L, table, "block", [&] { result.block = haylen::lua::Stack::read<std::int32_t>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "replacesOne", [&] { result.replacesOne = haylen::lua::Stack::read<bool>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "replaced", [&] { result.replaced = haylen::lua::Stack::read<std::int32_t>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "bottom", [&] { result.bottom = haylen::lua::Stack::read<std::int32_t>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "top", [&] { result.top = haylen::lua::Stack::read<std::int32_t>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "level", [&] { result.level = haylen::lua::Stack::read<float>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "noise", [&] { result.noise = readProcedural3dGenerators3DNoise(L, -1); });
        return result;
    }

    [[nodiscard]] static std::span<const HaylenProcedural3DGenerators3DVeins> readProcedural3dGenerators3DVeinsList(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        const auto count = static_cast<std::size_t>(luaL_len(L, table));
        const std::span<HaylenProcedural3DGenerators3DVeins> items = storage.makeItems<HaylenProcedural3DGenerators3DVeins>(count);
        const std::span<haylen::procedural3d::Generators3DClient::Veins> values = storage.makeItems<haylen::procedural3d::Generators3DClient::Veins>(count);
        for (std::size_t position = 0; position < count; ++position) {
            haylen::lua::ContractValues::readItem(L, table, position + 1, [&] { values[position] = readProcedural3dGenerators3DVeins(L, -1); });
            items[position] = haylen::procedural3d::Generators3DClient::Veins::toC(values[position]);
        }
        return items;
    }

    [[nodiscard]] static std::span<const HaylenString> readStringList(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        const auto count = static_cast<std::size_t>(luaL_len(L, table));
        const std::span<HaylenString> items = storage.makeItems<HaylenString>(count);
        for (std::size_t position = 0; position < count; ++position) {
            haylen::lua::ContractValues::readItem(L, table, position + 1, [&] { items[position] = haylen::core::ContractValues::toC(storage.keepText(haylen::lua::Stack::read<std::string_view>(L, -1))); });
        }
        return items;
    }
};

} // namespace haylen::lua::procedural3d
