// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `81ba7884f3894e19e6f9252019fa37e1a72e5f9477de10977c7d605c5deae93e`.
#pragma once

#include <array>
#include <cstddef>
#include <lua.hpp>
#include <span>
#include <string_view>

#include "haylen/3d/procedural/Generators3DClient.hpp"
#include "haylen/3d/procedural/Generators3DProvider.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/ScriptedProvider.hpp"
#include "haylen/lua/Stack.hpp"

namespace haylen::lua::procedural3d {

// The provider of the service `haylen.procedural3d.Generators3D` that a Lua table gives, calling the method of the table with the name of each function. The generators of 3D worlds that make no mesh: ground that rain and slides wear, boxes of tiles that fit together and boxes of blocks. The work runs on the workers of the task pool, and each call answers once through its callback on the frame thread, unless its owner ended before. The same options and the same seed make the same world on every platform.
class ScriptedGenerators3DProvider final : public haylen::procedural3d::Generators3DProvider, public haylen::lua::ScriptedProvider {
  public:
    ScriptedGenerators3DProvider() noexcept : ScriptedProvider(kName) {}

    static constexpr std::string_view kName = "haylen.procedural3d.Generators3D";

    [[nodiscard]] HaylenObject getProvidedObject() noexcept override {
        return getObject();
    }

    void erode(const haylen::procedural3d::Generators3DClient::Heights& ground, const haylen::procedural3d::Generators3DClient::ErosionOptions& options, HaylenOwner owner, HaylenCallback eroded) override {
        // clang-format off
        runMethod("erode", [&](lua_State* L) {
            pushProcedural3dGenerators3DHeights(L, ground);
            pushProcedural3dGenerators3DErosionOptions(L, options);
            haylen::lua::ContractValues::pushOwner(L, owner);
            haylen::lua::ContractValues::pushCallback(L, eroded, &callProcedural3dGenerators3DEroded);
            callCompleting(L, "erode", 4, kProcedural3dGenerators3DErodedFailure);
        });
        // clang-format on
    }

    void collapseTiles(const haylen::procedural3d::Generators3DClient::TileRules& rules, const haylen::procedural3d::Generators3DClient::CollapseOptions& options, HaylenOwner owner, HaylenCallback collapsed) override {
        // clang-format off
        runMethod("collapseTiles", [&](lua_State* L) {
            pushProcedural3dGenerators3DTileRules(L, rules);
            pushProcedural3dGenerators3DCollapseOptions(L, options);
            haylen::lua::ContractValues::pushOwner(L, owner);
            haylen::lua::ContractValues::pushCallback(L, collapsed, &callProcedural3dGenerators3DCollapsed);
            callCompleting(L, "collapseTiles", 4, kProcedural3dGenerators3DCollapsedFailure);
        });
        // clang-format on
    }

    void fillBlocks(const haylen::procedural3d::Generators3DClient::Heights& ground, const haylen::procedural3d::Generators3DClient::BlockOptions& options, HaylenOwner owner, HaylenCallback filled) override {
        // clang-format off
        runMethod("fillBlocks", [&](lua_State* L) {
            pushProcedural3dGenerators3DHeights(L, ground);
            pushProcedural3dGenerators3DBlockOptions(L, options);
            haylen::lua::ContractValues::pushOwner(L, owner);
            haylen::lua::ContractValues::pushCallback(L, filled, &callProcedural3dGenerators3DFilled);
            callCompleting(L, "fillBlocks", 4, kProcedural3dGenerators3DFilledFailure);
        });
        // clang-format on
    }

  private:
    static constexpr std::array<std::string_view, 1> kProcedural3dGenerators3DCollapsedFailureStates{"failed"};
    static constexpr FailedAnswer kProcedural3dGenerators3DCollapsedFailure{.holder = nullptr, .state = "outcome", .states = kProcedural3dGenerators3DCollapsedFailureStates, .message = "message", .data = nullptr};

    static constexpr std::array<std::string_view, 1> kProcedural3dGenerators3DErodedFailureStates{"failed"};
    static constexpr FailedAnswer kProcedural3dGenerators3DErodedFailure{.holder = nullptr, .state = "outcome", .states = kProcedural3dGenerators3DErodedFailureStates, .message = "message", .data = nullptr};

    static constexpr std::array<std::string_view, 1> kProcedural3dGenerators3DFilledFailureStates{"failed"};
    static constexpr FailedAnswer kProcedural3dGenerators3DFilledFailure{.holder = nullptr, .state = "outcome", .states = kProcedural3dGenerators3DFilledFailureStates, .message = "message", .data = nullptr};

    static void callProcedural3dGenerators3DCollapsed(lua_State* L, int index, const haylen::core::ContractCallback& callback) {
        haylen::lua::ContractValues::Storage storage;
        const haylen::procedural3d::Generators3DClient::Collapsed value = readProcedural3dGenerators3DCollapsed(L, index, storage);
        const HaylenProcedural3DGenerators3DCollapsed converted = haylen::procedural3d::Generators3DClient::Collapsed::toC(value);
        callback.invoke(converted.header);
    }

    static void callProcedural3dGenerators3DEroded(lua_State* L, int index, const haylen::core::ContractCallback& callback) {
        haylen::lua::ContractValues::Storage storage;
        const haylen::procedural3d::Generators3DClient::Eroded value = readProcedural3dGenerators3DEroded(L, index, storage);
        const HaylenProcedural3DGenerators3DEroded converted = haylen::procedural3d::Generators3DClient::Eroded::toC(value);
        callback.invoke(converted.header);
    }

    static void callProcedural3dGenerators3DFilled(lua_State* L, int index, const haylen::core::ContractCallback& callback) {
        haylen::lua::ContractValues::Storage storage;
        const haylen::procedural3d::Generators3DClient::Filled value = readProcedural3dGenerators3DFilled(L, index, storage);
        const HaylenProcedural3DGenerators3DFilled converted = haylen::procedural3d::Generators3DClient::Filled::toC(value);
        callback.invoke(converted.header);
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

    static void pushProcedural3dGenerators3DAxes(lua_State* L, const haylen::procedural3d::Generators3DClient::Axes& value) {
        lua_createtable(L, 0, 3);
        haylen::lua::Stack::push(L, value.x);
        lua_setfield(L, -2, "x");
        haylen::lua::Stack::push(L, value.y);
        lua_setfield(L, -2, "y");
        haylen::lua::Stack::push(L, value.z);
        lua_setfield(L, -2, "z");
    }

    static void pushProcedural3dGenerators3DBlockOptions(lua_State* L, const haylen::procedural3d::Generators3DClient::BlockOptions& value) {
        lua_createtable(L, 0, 6);
        haylen::lua::Stack::push(L, value.x);
        lua_setfield(L, -2, "x");
        haylen::lua::Stack::push(L, value.y);
        lua_setfield(L, -2, "y");
        haylen::lua::Stack::push(L, value.z);
        lua_setfield(L, -2, "z");
        haylen::lua::Stack::push(L, value.height);
        lua_setfield(L, -2, "height");
        pushProcedural3dGenerators3DLayerList(L, value.layers);
        lua_setfield(L, -2, "layers");
        pushProcedural3dGenerators3DVeinsList(L, value.veins);
        lua_setfield(L, -2, "veins");
    }

    static void pushProcedural3dGenerators3DCollapseOptions(lua_State* L, const haylen::procedural3d::Generators3DClient::CollapseOptions& value) {
        lua_createtable(L, 0, 8);
        haylen::lua::Stack::push(L, value.width);
        lua_setfield(L, -2, "width");
        haylen::lua::Stack::push(L, value.height);
        lua_setfield(L, -2, "height");
        haylen::lua::Stack::push(L, value.depth);
        lua_setfield(L, -2, "depth");
        pushProcedural3dGenerators3DAxes(L, value.periodic);
        lua_setfield(L, -2, "periodic");
        pushProcedural3dGenerators3DSides(L, value.border);
        lua_setfield(L, -2, "border");
        pushProcedural3dGenerators3DTileGrid(L, value.fixed);
        lua_setfield(L, -2, "fixed");
        haylen::lua::Stack::push(L, value.attempts);
        lua_setfield(L, -2, "attempts");
        haylen::lua::Stack::push(L, value.seed);
        lua_setfield(L, -2, "seed");
    }

    static void pushProcedural3dGenerators3DConnection(lua_State* L, const haylen::procedural3d::Generators3DClient::Connection& value) {
        lua_createtable(L, 0, 2);
        haylen::lua::Stack::push(L, value.first);
        lua_setfield(L, -2, "first");
        haylen::lua::Stack::push(L, value.second);
        lua_setfield(L, -2, "second");
    }

    static void pushProcedural3dGenerators3DConnectionList(lua_State* L, std::span<const HaylenProcedural3DGenerators3DConnection> items) {
        lua_createtable(L, static_cast<int>(items.size()), 0);
        for (std::size_t position = 0; position < items.size(); ++position) {
            pushProcedural3dGenerators3DConnection(L, haylen::procedural3d::Generators3DClient::Connection::fromC(items[position]));
            lua_rawseti(L, -2, static_cast<lua_Integer>(position + 1));
        }
    }

    static void pushProcedural3dGenerators3DErosionOptions(lua_State* L, const haylen::procedural3d::Generators3DClient::ErosionOptions& value) {
        lua_createtable(L, 0, 2);
        pushProcedural3dGenerators3DRain(L, value.rain);
        lua_setfield(L, -2, "rain");
        pushProcedural3dGenerators3DSlides(L, value.slides);
        lua_setfield(L, -2, "slides");
    }

    static void pushProcedural3dGenerators3DHeights(lua_State* L, const haylen::procedural3d::Generators3DClient::Heights& value) {
        lua_createtable(L, 0, 4);
        haylen::lua::Stack::push(L, value.width);
        lua_setfield(L, -2, "width");
        haylen::lua::Stack::push(L, value.depth);
        lua_setfield(L, -2, "depth");
        haylen::lua::Stack::push(L, value.spacing);
        lua_setfield(L, -2, "spacing");
        pushF32List(L, value.heights);
        lua_setfield(L, -2, "heights");
    }

    static void pushProcedural3dGenerators3DLayer(lua_State* L, const haylen::procedural3d::Generators3DClient::Layer& value) {
        lua_createtable(L, 0, 2);
        haylen::lua::Stack::push(L, value.block);
        lua_setfield(L, -2, "block");
        haylen::lua::Stack::push(L, value.thickness);
        lua_setfield(L, -2, "thickness");
    }

    static void pushProcedural3dGenerators3DLayerList(lua_State* L, std::span<const HaylenProcedural3DGenerators3DLayer> items) {
        lua_createtable(L, static_cast<int>(items.size()), 0);
        for (std::size_t position = 0; position < items.size(); ++position) {
            pushProcedural3dGenerators3DLayer(L, haylen::procedural3d::Generators3DClient::Layer::fromC(items[position]));
            lua_rawseti(L, -2, static_cast<lua_Integer>(position + 1));
        }
    }

    static void pushProcedural3dGenerators3DNoise(lua_State* L, const haylen::procedural3d::Generators3DClient::Noise& value) {
        lua_createtable(L, 0, 8);
        haylen::lua::Stack::push(L, value.seed);
        lua_setfield(L, -2, "seed");
        haylen::lua::Stack::push(L, value.frequency);
        lua_setfield(L, -2, "frequency");
        haylen::lua::Stack::push(L, value.basis);
        lua_setfield(L, -2, "basis");
        haylen::lua::Stack::push(L, value.fractal);
        lua_setfield(L, -2, "fractal");
        haylen::lua::Stack::push(L, value.octaves);
        lua_setfield(L, -2, "octaves");
        haylen::lua::Stack::push(L, value.lacunarity);
        lua_setfield(L, -2, "lacunarity");
        haylen::lua::Stack::push(L, value.gain);
        lua_setfield(L, -2, "gain");
        haylen::lua::Stack::push(L, value.pingPongStrength);
        lua_setfield(L, -2, "pingPongStrength");
    }

    static void pushProcedural3dGenerators3DPair(lua_State* L, const haylen::procedural3d::Generators3DClient::Pair& value) {
        lua_createtable(L, 0, 5);
        haylen::lua::Stack::push(L, value.first);
        lua_setfield(L, -2, "first");
        haylen::lua::Stack::push(L, value.firstTurns);
        lua_setfield(L, -2, "firstTurns");
        haylen::lua::Stack::push(L, value.second);
        lua_setfield(L, -2, "second");
        haylen::lua::Stack::push(L, value.secondTurns);
        lua_setfield(L, -2, "secondTurns");
        haylen::lua::Stack::push(L, value.direction);
        lua_setfield(L, -2, "direction");
    }

    static void pushProcedural3dGenerators3DPairList(lua_State* L, std::span<const HaylenProcedural3DGenerators3DPair> items) {
        lua_createtable(L, static_cast<int>(items.size()), 0);
        for (std::size_t position = 0; position < items.size(); ++position) {
            pushProcedural3dGenerators3DPair(L, haylen::procedural3d::Generators3DClient::Pair::fromC(items[position]));
            lua_rawseti(L, -2, static_cast<lua_Integer>(position + 1));
        }
    }

    static void pushProcedural3dGenerators3DRain(lua_State* L, const haylen::procedural3d::Generators3DClient::Rain& value) {
        lua_createtable(L, 0, 9);
        haylen::lua::Stack::push(L, value.seed);
        lua_setfield(L, -2, "seed");
        haylen::lua::Stack::push(L, value.drops);
        lua_setfield(L, -2, "drops");
        haylen::lua::Stack::push(L, value.steps);
        lua_setfield(L, -2, "steps");
        haylen::lua::Stack::push(L, value.inertia);
        lua_setfield(L, -2, "inertia");
        haylen::lua::Stack::push(L, value.capacity);
        lua_setfield(L, -2, "capacity");
        haylen::lua::Stack::push(L, value.erosion);
        lua_setfield(L, -2, "erosion");
        haylen::lua::Stack::push(L, value.deposition);
        lua_setfield(L, -2, "deposition");
        haylen::lua::Stack::push(L, value.gravity);
        lua_setfield(L, -2, "gravity");
        haylen::lua::Stack::push(L, value.radius);
        lua_setfield(L, -2, "radius");
    }

    static void pushProcedural3dGenerators3DSides(lua_State* L, const haylen::procedural3d::Generators3DClient::Sides& value) {
        lua_createtable(L, 0, 6);
        haylen::lua::Stack::push(L, value.right);
        lua_setfield(L, -2, "right");
        haylen::lua::Stack::push(L, value.up);
        lua_setfield(L, -2, "up");
        haylen::lua::Stack::push(L, value.back);
        lua_setfield(L, -2, "back");
        haylen::lua::Stack::push(L, value.left);
        lua_setfield(L, -2, "left");
        haylen::lua::Stack::push(L, value.down);
        lua_setfield(L, -2, "down");
        haylen::lua::Stack::push(L, value.forward);
        lua_setfield(L, -2, "forward");
    }

    static void pushProcedural3dGenerators3DSlides(lua_State* L, const haylen::procedural3d::Generators3DClient::Slides& value) {
        lua_createtable(L, 0, 3);
        haylen::lua::Stack::push(L, value.passes);
        lua_setfield(L, -2, "passes");
        haylen::lua::Stack::push(L, value.restAngle);
        lua_setfield(L, -2, "restAngle");
        haylen::lua::Stack::push(L, value.rate);
        lua_setfield(L, -2, "rate");
    }

    static void pushProcedural3dGenerators3DTile(lua_State* L, const haylen::procedural3d::Generators3DClient::Tile& value) {
        lua_createtable(L, 0, 3);
        pushProcedural3dGenerators3DSides(L, value.sides);
        lua_setfield(L, -2, "sides");
        haylen::lua::Stack::push(L, value.turns);
        lua_setfield(L, -2, "turns");
        haylen::lua::Stack::push(L, value.weight);
        lua_setfield(L, -2, "weight");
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

    static void pushProcedural3dGenerators3DTileList(lua_State* L, std::span<const HaylenProcedural3DGenerators3DTile> items) {
        lua_createtable(L, static_cast<int>(items.size()), 0);
        for (std::size_t position = 0; position < items.size(); ++position) {
            pushProcedural3dGenerators3DTile(L, haylen::procedural3d::Generators3DClient::Tile::fromC(items[position]));
            lua_rawseti(L, -2, static_cast<lua_Integer>(position + 1));
        }
    }

    static void pushProcedural3dGenerators3DTileRules(lua_State* L, const haylen::procedural3d::Generators3DClient::TileRules& value) {
        lua_createtable(L, 0, 10);
        pushProcedural3dGenerators3DTileList(L, value.tiles);
        lua_setfield(L, -2, "tiles");
        pushProcedural3dGenerators3DConnectionList(L, value.connections);
        lua_setfield(L, -2, "connections");
        pushStringList(L, value.oneSided);
        lua_setfield(L, -2, "oneSided");
        pushStringList(L, value.aligned);
        lua_setfield(L, -2, "aligned");
        pushProcedural3dGenerators3DTileGrid(L, value.sample);
        lua_setfield(L, -2, "sample");
        pushI32List(L, value.sampleTurns);
        lua_setfield(L, -2, "sampleTurns");
        pushF32List(L, value.weights);
        lua_setfield(L, -2, "weights");
        pushProcedural3dGenerators3DAxes(L, value.periodicSample);
        lua_setfield(L, -2, "periodicSample");
        haylen::lua::Stack::push(L, value.turned);
        lua_setfield(L, -2, "turned");
        pushProcedural3dGenerators3DPairList(L, value.pairs);
        lua_setfield(L, -2, "pairs");
    }

    static void pushProcedural3dGenerators3DVeins(lua_State* L, const haylen::procedural3d::Generators3DClient::Veins& value) {
        lua_createtable(L, 0, 7);
        haylen::lua::Stack::push(L, value.block);
        lua_setfield(L, -2, "block");
        haylen::lua::Stack::push(L, value.replacesOne);
        lua_setfield(L, -2, "replacesOne");
        haylen::lua::Stack::push(L, value.replaced);
        lua_setfield(L, -2, "replaced");
        haylen::lua::Stack::push(L, value.bottom);
        lua_setfield(L, -2, "bottom");
        haylen::lua::Stack::push(L, value.top);
        lua_setfield(L, -2, "top");
        haylen::lua::Stack::push(L, value.level);
        lua_setfield(L, -2, "level");
        pushProcedural3dGenerators3DNoise(L, value.noise);
        lua_setfield(L, -2, "noise");
    }

    static void pushProcedural3dGenerators3DVeinsList(lua_State* L, std::span<const HaylenProcedural3DGenerators3DVeins> items) {
        lua_createtable(L, static_cast<int>(items.size()), 0);
        for (std::size_t position = 0; position < items.size(); ++position) {
            pushProcedural3dGenerators3DVeins(L, haylen::procedural3d::Generators3DClient::Veins::fromC(items[position]));
            lua_rawseti(L, -2, static_cast<lua_Integer>(position + 1));
        }
    }

    static void pushStringList(lua_State* L, std::span<const HaylenString> items) {
        lua_createtable(L, static_cast<int>(items.size()), 0);
        for (std::size_t position = 0; position < items.size(); ++position) {
            haylen::lua::Stack::push(L, haylen::core::ContractValues::fromC(items[position]));
            lua_rawseti(L, -2, static_cast<lua_Integer>(position + 1));
        }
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

    [[nodiscard]] static haylen::procedural3d::Generators3DClient::Blocks readProcedural3dGenerators3DBlocks(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::procedural3d::Generators3DClient::Blocks result;
        haylen::lua::ContractValues::readField(L, table, "width", [&] { result.width = haylen::lua::Stack::read<std::int32_t>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "height", [&] { result.height = haylen::lua::Stack::read<std::int32_t>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "depth", [&] { result.depth = haylen::lua::Stack::read<std::int32_t>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "blocks", [&] { result.blocks = readI32List(L, -1, storage); });
        return result;
    }

    [[nodiscard]] static haylen::procedural3d::Generators3DClient::Collapsed readProcedural3dGenerators3DCollapsed(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::procedural3d::Generators3DClient::Collapsed result;
        haylen::lua::ContractValues::readField(L, table, "outcome", [&] { result.outcome = haylen::lua::Stack::read<haylen::procedural3d::Generators3DClient::Outcome>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "grid", [&] { result.grid = readProcedural3dGenerators3DTileGrid(L, -1, storage); });
        haylen::lua::ContractValues::readField(L, table, "message", [&] { result.message = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, -1)); });
        return result;
    }

    [[nodiscard]] static haylen::procedural3d::Generators3DClient::Eroded readProcedural3dGenerators3DEroded(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::procedural3d::Generators3DClient::Eroded result;
        haylen::lua::ContractValues::readField(L, table, "outcome", [&] { result.outcome = haylen::lua::Stack::read<haylen::procedural3d::Generators3DClient::Outcome>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "heights", [&] { result.heights = readF32List(L, -1, storage); });
        haylen::lua::ContractValues::readField(L, table, "worn", [&] { result.worn = readF32List(L, -1, storage); });
        haylen::lua::ContractValues::readField(L, table, "settled", [&] { result.settled = readF32List(L, -1, storage); });
        haylen::lua::ContractValues::readField(L, table, "message", [&] { result.message = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, -1)); });
        return result;
    }

    [[nodiscard]] static haylen::procedural3d::Generators3DClient::Filled readProcedural3dGenerators3DFilled(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::procedural3d::Generators3DClient::Filled result;
        haylen::lua::ContractValues::readField(L, table, "outcome", [&] { result.outcome = haylen::lua::Stack::read<haylen::procedural3d::Generators3DClient::Outcome>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "blocks", [&] { result.blocks = readProcedural3dGenerators3DBlocks(L, -1, storage); });
        haylen::lua::ContractValues::readField(L, table, "message", [&] { result.message = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, -1)); });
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
};

} // namespace haylen::lua::procedural3d
