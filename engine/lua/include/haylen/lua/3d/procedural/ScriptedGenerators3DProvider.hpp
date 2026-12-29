// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `b88c4f4c2b4e6c356940130db37c3971f353e7338a6601a7627b27598c72c063`.
#pragma once

#include <array>
#include <cstddef>
#include <lua.hpp>
#include <span>
#include <string>
#include <string_view>

#include "haylen/3d/procedural/Generators3DClient.hpp"
#include "haylen/3d/procedural/Generators3DProvider.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/ScriptedProvider.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/TypeConverter.hpp"

namespace haylen::lua::procedural3d {

// The provider of the service `haylen.procedural3d.Generators3D` that a Lua table gives, calling the method of the table with the name of each function. The generators of 3D worlds: ground that rain and slides wear, boxes of tiles that fit together, boxes of blocks, buildings, cities, plants, trees and solids that shapes join and cut, with their meshes as plain lists of vertices and triangles. The work runs on the workers of the task pool, and each call answers once through its callback on the frame thread, unless its owner ended before. The same options and the same seed make the same world on every platform.
class ScriptedGenerators3DProvider final : public haylen::procedural3d::Generators3DProvider, public haylen::lua::ScriptedProvider {
  public:
    ScriptedGenerators3DProvider() noexcept : ScriptedProvider(kName) {}

    static constexpr std::string_view kName = "haylen.procedural3d.Generators3D";

    [[nodiscard]] HaylenObject getProvidedObject() noexcept override {
        return getObject();
    }

    [[nodiscard]] HaylenObject* findProvidedInner() noexcept override {
        return &getInnerObject();
    }

    [[nodiscard]] std::string findMissing(lua_State* L, int index) const override {
        return nameMissing(L, index, {"erode", "collapseTiles", "fillBlocks", "meshBuilding", "planCity", "growPlant", "growTree", "meshTree", "meshBlocks", "editField", "meshSurface"});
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

    void meshBuilding(const haylen::procedural3d::Generators3DClient::BuildingOptions& options, HaylenOwner owner, HaylenCallback built) override {
        // clang-format off
        runMethod("meshBuilding", [&](lua_State* L) {
            pushProcedural3dGenerators3DBuildingOptions(L, options);
            haylen::lua::ContractValues::pushOwner(L, owner);
            haylen::lua::ContractValues::pushCallback(L, built, &callProcedural3dGenerators3DBuilt);
            callCompleting(L, "meshBuilding", 3, kProcedural3dGenerators3DBuiltFailure);
        });
        // clang-format on
    }

    void planCity(const haylen::procedural3d::Generators3DClient::CityOptions& options, HaylenOwner owner, HaylenCallback planned) override {
        // clang-format off
        runMethod("planCity", [&](lua_State* L) {
            pushProcedural3dGenerators3DCityOptions(L, options);
            haylen::lua::ContractValues::pushOwner(L, owner);
            haylen::lua::ContractValues::pushCallback(L, planned, &callProcedural3dGenerators3DPlanned);
            callCompleting(L, "planCity", 3, kProcedural3dGenerators3DPlannedFailure);
        });
        // clang-format on
    }

    void growPlant(const haylen::procedural3d::Generators3DClient::PlantOptions& options, HaylenOwner owner, HaylenCallback grown) override {
        // clang-format off
        runMethod("growPlant", [&](lua_State* L) {
            pushProcedural3dGenerators3DPlantOptions(L, options);
            haylen::lua::ContractValues::pushOwner(L, owner);
            haylen::lua::ContractValues::pushCallback(L, grown, &callProcedural3dGenerators3DGrown);
            callCompleting(L, "growPlant", 3, kProcedural3dGenerators3DGrownFailure);
        });
        // clang-format on
    }

    void growTree(const haylen::procedural3d::Generators3DClient::CrownOptions& options, HaylenOwner owner, HaylenCallback grown) override {
        // clang-format off
        runMethod("growTree", [&](lua_State* L) {
            pushProcedural3dGenerators3DCrownOptions(L, options);
            haylen::lua::ContractValues::pushOwner(L, owner);
            haylen::lua::ContractValues::pushCallback(L, grown, &callProcedural3dGenerators3DGrown);
            callCompleting(L, "growTree", 3, kProcedural3dGenerators3DGrownFailure);
        });
        // clang-format on
    }

    void meshTree(const haylen::procedural3d::Generators3DClient::Tree& tree, const haylen::procedural3d::Generators3DClient::TreeMeshOptions& options, HaylenOwner owner, HaylenCallback built) override {
        // clang-format off
        runMethod("meshTree", [&](lua_State* L) {
            pushProcedural3dGenerators3DTree(L, tree);
            pushProcedural3dGenerators3DTreeMeshOptions(L, options);
            haylen::lua::ContractValues::pushOwner(L, owner);
            haylen::lua::ContractValues::pushCallback(L, built, &callProcedural3dGenerators3DBuilt);
            callCompleting(L, "meshTree", 4, kProcedural3dGenerators3DBuiltFailure);
        });
        // clang-format on
    }

    void meshBlocks(const haylen::procedural3d::Generators3DClient::Blocks& blocks, const haylen::procedural3d::Generators3DClient::BlockMeshOptions& options, HaylenOwner owner, HaylenCallback built) override {
        // clang-format off
        runMethod("meshBlocks", [&](lua_State* L) {
            pushProcedural3dGenerators3DBlocks(L, blocks);
            pushProcedural3dGenerators3DBlockMeshOptions(L, options);
            haylen::lua::ContractValues::pushOwner(L, owner);
            haylen::lua::ContractValues::pushCallback(L, built, &callProcedural3dGenerators3DBuilt);
            callCompleting(L, "meshBlocks", 4, kProcedural3dGenerators3DBuiltFailure);
        });
        // clang-format on
    }

    void editField(const haylen::procedural3d::Generators3DClient::Field& field, std::span<const HaylenProcedural3DGenerators3DFieldEdit> edits, HaylenOwner owner, HaylenCallback edited) override {
        // clang-format off
        runMethod("editField", [&](lua_State* L) {
            pushProcedural3dGenerators3DField(L, field);
            pushProcedural3dGenerators3DFieldEditList(L, edits);
            haylen::lua::ContractValues::pushOwner(L, owner);
            haylen::lua::ContractValues::pushCallback(L, edited, &callProcedural3dGenerators3DEdited);
            callCompleting(L, "editField", 4, kProcedural3dGenerators3DEditedFailure);
        });
        // clang-format on
    }

    void meshSurface(const haylen::procedural3d::Generators3DClient::Field& field, const haylen::procedural3d::Generators3DClient::SurfaceOptions& options, HaylenOwner owner, HaylenCallback built) override {
        // clang-format off
        runMethod("meshSurface", [&](lua_State* L) {
            pushProcedural3dGenerators3DField(L, field);
            pushProcedural3dGenerators3DSurfaceOptions(L, options);
            haylen::lua::ContractValues::pushOwner(L, owner);
            haylen::lua::ContractValues::pushCallback(L, built, &callProcedural3dGenerators3DBuilt);
            callCompleting(L, "meshSurface", 4, kProcedural3dGenerators3DBuiltFailure);
        });
        // clang-format on
    }

  private:
    static constexpr std::array<std::string_view, 1> kProcedural3dGenerators3DBuiltFailureStates{"failed"};
    static constexpr FailedAnswer kProcedural3dGenerators3DBuiltFailure{.holder = nullptr, .state = "outcome", .states = kProcedural3dGenerators3DBuiltFailureStates, .code = nullptr, .message = "message", .data = nullptr};

    static constexpr std::array<std::string_view, 1> kProcedural3dGenerators3DCollapsedFailureStates{"failed"};
    static constexpr FailedAnswer kProcedural3dGenerators3DCollapsedFailure{.holder = nullptr, .state = "outcome", .states = kProcedural3dGenerators3DCollapsedFailureStates, .code = nullptr, .message = "message", .data = nullptr};

    static constexpr std::array<std::string_view, 1> kProcedural3dGenerators3DEditedFailureStates{"failed"};
    static constexpr FailedAnswer kProcedural3dGenerators3DEditedFailure{.holder = nullptr, .state = "outcome", .states = kProcedural3dGenerators3DEditedFailureStates, .code = nullptr, .message = "message", .data = nullptr};

    static constexpr std::array<std::string_view, 1> kProcedural3dGenerators3DErodedFailureStates{"failed"};
    static constexpr FailedAnswer kProcedural3dGenerators3DErodedFailure{.holder = nullptr, .state = "outcome", .states = kProcedural3dGenerators3DErodedFailureStates, .code = nullptr, .message = "message", .data = nullptr};

    static constexpr std::array<std::string_view, 1> kProcedural3dGenerators3DFilledFailureStates{"failed"};
    static constexpr FailedAnswer kProcedural3dGenerators3DFilledFailure{.holder = nullptr, .state = "outcome", .states = kProcedural3dGenerators3DFilledFailureStates, .code = nullptr, .message = "message", .data = nullptr};

    static constexpr std::array<std::string_view, 1> kProcedural3dGenerators3DGrownFailureStates{"failed"};
    static constexpr FailedAnswer kProcedural3dGenerators3DGrownFailure{.holder = nullptr, .state = "outcome", .states = kProcedural3dGenerators3DGrownFailureStates, .code = nullptr, .message = "message", .data = nullptr};

    static constexpr std::array<std::string_view, 1> kProcedural3dGenerators3DPlannedFailureStates{"failed"};
    static constexpr FailedAnswer kProcedural3dGenerators3DPlannedFailure{.holder = nullptr, .state = "outcome", .states = kProcedural3dGenerators3DPlannedFailureStates, .code = nullptr, .message = "message", .data = nullptr};

    static void callProcedural3dGenerators3DBuilt(lua_State* L, int index, const haylen::core::ContractCallback& callback) {
        haylen::lua::ContractValues::Storage storage;
        const haylen::procedural3d::Generators3DClient::Built value = readProcedural3dGenerators3DBuilt(L, index, storage);
        const HaylenProcedural3DGenerators3DBuilt converted = haylen::procedural3d::Generators3DClient::Built::toC(value);
        callback.invoke(converted.header);
    }

    static void callProcedural3dGenerators3DCollapsed(lua_State* L, int index, const haylen::core::ContractCallback& callback) {
        haylen::lua::ContractValues::Storage storage;
        const haylen::procedural3d::Generators3DClient::Collapsed value = readProcedural3dGenerators3DCollapsed(L, index, storage);
        const HaylenProcedural3DGenerators3DCollapsed converted = haylen::procedural3d::Generators3DClient::Collapsed::toC(value);
        callback.invoke(converted.header);
    }

    static void callProcedural3dGenerators3DEdited(lua_State* L, int index, const haylen::core::ContractCallback& callback) {
        haylen::lua::ContractValues::Storage storage;
        const haylen::procedural3d::Generators3DClient::Edited value = readProcedural3dGenerators3DEdited(L, index, storage);
        const HaylenProcedural3DGenerators3DEdited converted = haylen::procedural3d::Generators3DClient::Edited::toC(value);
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

    static void callProcedural3dGenerators3DGrown(lua_State* L, int index, const haylen::core::ContractCallback& callback) {
        haylen::lua::ContractValues::Storage storage;
        const haylen::procedural3d::Generators3DClient::Grown value = readProcedural3dGenerators3DGrown(L, index, storage);
        const HaylenProcedural3DGenerators3DGrown converted = haylen::procedural3d::Generators3DClient::Grown::toC(value);
        callback.invoke(converted.header);
    }

    static void callProcedural3dGenerators3DPlanned(lua_State* L, int index, const haylen::core::ContractCallback& callback) {
        haylen::lua::ContractValues::Storage storage;
        const haylen::procedural3d::Generators3DClient::Planned value = readProcedural3dGenerators3DPlanned(L, index, storage);
        const HaylenProcedural3DGenerators3DPlanned converted = haylen::procedural3d::Generators3DClient::Planned::toC(value);
        callback.invoke(converted.header);
    }

    static void pushColorList(lua_State* L, std::span<const HaylenColor> items) {
        lua_createtable(L, static_cast<int>(items.size()), 0);
        for (std::size_t position = 0; position < items.size(); ++position) {
            haylen::lua::Stack::push(L, haylen::core::ContractValues::fromC(items[position]));
            lua_rawseti(L, -2, static_cast<lua_Integer>(position + 1));
        }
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

    static void pushProcedural3dGenerators3DBlockKind(lua_State* L, const haylen::procedural3d::Generators3DClient::BlockKind& value) {
        lua_createtable(L, 0, 5);
        haylen::lua::Stack::push(L, value.top);
        lua_setfield(L, -2, "top");
        haylen::lua::Stack::push(L, value.side);
        lua_setfield(L, -2, "side");
        haylen::lua::Stack::push(L, value.bottom);
        lua_setfield(L, -2, "bottom");
        haylen::lua::Stack::push(L, value.color);
        lua_setfield(L, -2, "color");
        haylen::lua::Stack::push(L, value.transparent);
        lua_setfield(L, -2, "transparent");
    }

    static void pushProcedural3dGenerators3DBlockKindList(lua_State* L, std::span<const HaylenProcedural3DGenerators3DBlockKind> items) {
        lua_createtable(L, static_cast<int>(items.size()), 0);
        for (std::size_t position = 0; position < items.size(); ++position) {
            pushProcedural3dGenerators3DBlockKind(L, haylen::procedural3d::Generators3DClient::BlockKind::fromC(items[position]));
            lua_rawseti(L, -2, static_cast<lua_Integer>(position + 1));
        }
    }

    static void pushProcedural3dGenerators3DBlockMeshOptions(lua_State* L, const haylen::procedural3d::Generators3DClient::BlockMeshOptions& value) {
        lua_createtable(L, 0, 8);
        haylen::lua::Stack::push(L, value.x);
        lua_setfield(L, -2, "x");
        haylen::lua::Stack::push(L, value.y);
        lua_setfield(L, -2, "y");
        haylen::lua::Stack::push(L, value.z);
        lua_setfield(L, -2, "z");
        haylen::lua::Stack::push(L, value.spacing);
        lua_setfield(L, -2, "spacing");
        pushProcedural3dGenerators3DBlockKindList(L, value.kinds);
        lua_setfield(L, -2, "kinds");
        haylen::lua::Stack::push(L, value.occlusion);
        lua_setfield(L, -2, "occlusion");
        haylen::lua::Stack::push(L, value.merged);
        lua_setfield(L, -2, "merged");
        haylen::lua::Stack::push(L, value.bordered);
        lua_setfield(L, -2, "bordered");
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

    static void pushProcedural3dGenerators3DBuildingOptions(lua_State* L, const haylen::procedural3d::Generators3DClient::BuildingOptions& value) {
        lua_createtable(L, 0, 6);
        pushProcedural3dGenerators3DOutlineList(L, value.plan);
        lua_setfield(L, -2, "plan");
        haylen::lua::Stack::push(L, value.floors);
        lua_setfield(L, -2, "floors");
        haylen::lua::Stack::push(L, value.floorHeight);
        lua_setfield(L, -2, "floorHeight");
        haylen::lua::Stack::push(L, value.groundFloorHeight);
        lua_setfield(L, -2, "groundFloorHeight");
        pushProcedural3dGenerators3DWindows(L, value.windows);
        lua_setfield(L, -2, "windows");
        pushProcedural3dGenerators3DRoof(L, value.roof);
        lua_setfield(L, -2, "roof");
    }

    static void pushProcedural3dGenerators3DCityOptions(lua_State* L, const haylen::procedural3d::Generators3DClient::CityOptions& value) {
        lua_createtable(L, 0, 13);
        pushVec2List(L, value.outline);
        lua_setfield(L, -2, "outline");
        haylen::lua::Stack::push(L, value.blockArea);
        lua_setfield(L, -2, "blockArea");
        haylen::lua::Stack::push(L, value.streetWidth);
        lua_setfield(L, -2, "streetWidth");
        haylen::lua::Stack::push(L, value.avenueWidth);
        lua_setfield(L, -2, "avenueWidth");
        haylen::lua::Stack::push(L, value.avenues);
        lua_setfield(L, -2, "avenues");
        haylen::lua::Stack::push(L, value.sidewalk);
        lua_setfield(L, -2, "sidewalk");
        haylen::lua::Stack::push(L, value.lotArea);
        lua_setfield(L, -2, "lotArea");
        haylen::lua::Stack::push(L, value.minLotWidth);
        lua_setfield(L, -2, "minLotWidth");
        haylen::lua::Stack::push(L, value.variation);
        lua_setfield(L, -2, "variation");
        haylen::lua::Stack::push(L, value.irregularity);
        lua_setfield(L, -2, "irregularity");
        haylen::lua::Stack::push(L, value.seed);
        lua_setfield(L, -2, "seed");
        haylen::lua::Stack::push(L, value.ground);
        lua_setfield(L, -2, "ground");
        haylen::lua::Stack::push(L, value.curb);
        lua_setfield(L, -2, "curb");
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

    static void pushProcedural3dGenerators3DCrownOptions(lua_State* L, const haylen::procedural3d::Generators3DClient::CrownOptions& value) {
        lua_createtable(L, 0, 11);
        haylen::lua::Stack::push(L, value.crown);
        lua_setfield(L, -2, "crown");
        haylen::lua::Stack::push(L, value.shape);
        lua_setfield(L, -2, "shape");
        haylen::lua::Stack::push(L, value.pointCount);
        lua_setfield(L, -2, "pointCount");
        pushVec3List(L, value.points);
        lua_setfield(L, -2, "points");
        haylen::lua::Stack::push(L, value.root);
        lua_setfield(L, -2, "root");
        haylen::lua::Stack::push(L, value.segmentLength);
        lua_setfield(L, -2, "segmentLength");
        haylen::lua::Stack::push(L, value.influenceDistance);
        lua_setfield(L, -2, "influenceDistance");
        haylen::lua::Stack::push(L, value.killDistance);
        lua_setfield(L, -2, "killDistance");
        haylen::lua::Stack::push(L, value.lift);
        lua_setfield(L, -2, "lift");
        pushProcedural3dGenerators3DThickness(L, value.thickness);
        lua_setfield(L, -2, "thickness");
        haylen::lua::Stack::push(L, value.seed);
        lua_setfield(L, -2, "seed");
    }

    static void pushProcedural3dGenerators3DErosionOptions(lua_State* L, const haylen::procedural3d::Generators3DClient::ErosionOptions& value) {
        lua_createtable(L, 0, 2);
        pushProcedural3dGenerators3DRain(L, value.rain);
        lua_setfield(L, -2, "rain");
        pushProcedural3dGenerators3DSlides(L, value.slides);
        lua_setfield(L, -2, "slides");
    }

    static void pushProcedural3dGenerators3DField(lua_State* L, const haylen::procedural3d::Generators3DClient::Field& value) {
        lua_createtable(L, 0, 8);
        haylen::lua::Stack::push(L, value.width);
        lua_setfield(L, -2, "width");
        haylen::lua::Stack::push(L, value.height);
        lua_setfield(L, -2, "height");
        haylen::lua::Stack::push(L, value.depth);
        lua_setfield(L, -2, "depth");
        haylen::lua::Stack::push(L, value.spacing);
        lua_setfield(L, -2, "spacing");
        haylen::lua::Stack::push(L, value.origin);
        lua_setfield(L, -2, "origin");
        haylen::lua::Stack::push(L, value.band);
        lua_setfield(L, -2, "band");
        pushF32List(L, value.values);
        lua_setfield(L, -2, "values");
        pushColorList(L, value.colors);
        lua_setfield(L, -2, "colors");
    }

    static void pushProcedural3dGenerators3DFieldEdit(lua_State* L, const haylen::procedural3d::Generators3DClient::FieldEdit& value) {
        lua_createtable(L, 0, 5);
        haylen::lua::Stack::push(L, value.operation);
        lua_setfield(L, -2, "operation");
        pushProcedural3dGenerators3DFieldShape(L, value.shape);
        lua_setfield(L, -2, "shape");
        haylen::lua::Stack::push(L, value.blend);
        lua_setfield(L, -2, "blend");
        haylen::lua::Stack::push(L, value.painted);
        lua_setfield(L, -2, "painted");
        haylen::lua::Stack::push(L, value.color);
        lua_setfield(L, -2, "color");
    }

    static void pushProcedural3dGenerators3DFieldEditList(lua_State* L, std::span<const HaylenProcedural3DGenerators3DFieldEdit> items) {
        lua_createtable(L, static_cast<int>(items.size()), 0);
        for (std::size_t position = 0; position < items.size(); ++position) {
            pushProcedural3dGenerators3DFieldEdit(L, haylen::procedural3d::Generators3DClient::FieldEdit::fromC(items[position]));
            lua_rawseti(L, -2, static_cast<lua_Integer>(position + 1));
        }
    }

    static void pushProcedural3dGenerators3DFieldShape(lua_State* L, const haylen::procedural3d::Generators3DClient::FieldShape& value) {
        lua_createtable(L, 0, 10);
        haylen::lua::Stack::push(L, value.form);
        lua_setfield(L, -2, "form");
        haylen::lua::Stack::push(L, value.center);
        lua_setfield(L, -2, "center");
        haylen::lua::Stack::push(L, value.rotation);
        lua_setfield(L, -2, "rotation");
        haylen::lua::Stack::push(L, value.size);
        lua_setfield(L, -2, "size");
        haylen::lua::Stack::push(L, value.rounding);
        lua_setfield(L, -2, "rounding");
        haylen::lua::Stack::push(L, value.radius);
        lua_setfield(L, -2, "radius");
        haylen::lua::Stack::push(L, value.height);
        lua_setfield(L, -2, "height");
        haylen::lua::Stack::push(L, value.tube);
        lua_setfield(L, -2, "tube");
        haylen::lua::Stack::push(L, value.level);
        lua_setfield(L, -2, "level");
        pushProcedural3dGenerators3DRelief(L, value.relief);
        lua_setfield(L, -2, "relief");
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

    static void pushProcedural3dGenerators3DLeaves(lua_State* L, const haylen::procedural3d::Generators3DClient::Leaves& value) {
        lua_createtable(L, 0, 7);
        haylen::lua::Stack::push(L, value.cards);
        lua_setfield(L, -2, "cards");
        haylen::lua::Stack::push(L, value.size);
        lua_setfield(L, -2, "size");
        haylen::lua::Stack::push(L, value.spacing);
        lua_setfield(L, -2, "spacing");
        haylen::lua::Stack::push(L, value.maxRadius);
        lua_setfield(L, -2, "maxRadius");
        haylen::lua::Stack::push(L, value.tilt);
        lua_setfield(L, -2, "tilt");
        haylen::lua::Stack::push(L, value.variation);
        lua_setfield(L, -2, "variation");
        haylen::lua::Stack::push(L, value.roundness);
        lua_setfield(L, -2, "roundness");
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

    static void pushProcedural3dGenerators3DOutline(lua_State* L, const haylen::procedural3d::Generators3DClient::Outline& value) {
        lua_createtable(L, 0, 1);
        pushVec2List(L, value.points);
        lua_setfield(L, -2, "points");
    }

    static void pushProcedural3dGenerators3DOutlineList(lua_State* L, std::span<const HaylenProcedural3DGenerators3DOutline> items) {
        lua_createtable(L, static_cast<int>(items.size()), 0);
        for (std::size_t position = 0; position < items.size(); ++position) {
            pushProcedural3dGenerators3DOutline(L, haylen::procedural3d::Generators3DClient::Outline::fromC(items[position]));
            lua_rawseti(L, -2, static_cast<lua_Integer>(position + 1));
        }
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

    static void pushProcedural3dGenerators3DPlantOptions(lua_State* L, const haylen::procedural3d::Generators3DClient::PlantOptions& value) {
        lua_createtable(L, 0, 11);
        haylen::lua::Stack::push(L, value.axiom);
        lua_setfield(L, -2, "axiom");
        pushProcedural3dGenerators3DPlantRuleList(L, value.rules);
        lua_setfield(L, -2, "rules");
        haylen::lua::Stack::push(L, value.rounds);
        lua_setfield(L, -2, "rounds");
        haylen::lua::Stack::push(L, value.angle);
        lua_setfield(L, -2, "angle");
        haylen::lua::Stack::push(L, value.step);
        lua_setfield(L, -2, "step");
        haylen::lua::Stack::push(L, value.lengthScale);
        lua_setfield(L, -2, "lengthScale");
        haylen::lua::Stack::push(L, value.angleVariation);
        lua_setfield(L, -2, "angleVariation");
        haylen::lua::Stack::push(L, value.stepVariation);
        lua_setfield(L, -2, "stepVariation");
        haylen::lua::Stack::push(L, value.bend);
        lua_setfield(L, -2, "bend");
        pushProcedural3dGenerators3DThickness(L, value.thickness);
        lua_setfield(L, -2, "thickness");
        haylen::lua::Stack::push(L, value.seed);
        lua_setfield(L, -2, "seed");
    }

    static void pushProcedural3dGenerators3DPlantRule(lua_State* L, const haylen::procedural3d::Generators3DClient::PlantRule& value) {
        lua_createtable(L, 0, 3);
        haylen::lua::Stack::push(L, value.symbol);
        lua_setfield(L, -2, "symbol");
        haylen::lua::Stack::push(L, value.text);
        lua_setfield(L, -2, "text");
        haylen::lua::Stack::push(L, value.weight);
        lua_setfield(L, -2, "weight");
    }

    static void pushProcedural3dGenerators3DPlantRuleList(lua_State* L, std::span<const HaylenProcedural3DGenerators3DPlantRule> items) {
        lua_createtable(L, static_cast<int>(items.size()), 0);
        for (std::size_t position = 0; position < items.size(); ++position) {
            pushProcedural3dGenerators3DPlantRule(L, haylen::procedural3d::Generators3DClient::PlantRule::fromC(items[position]));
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

    static void pushProcedural3dGenerators3DRelief(lua_State* L, const haylen::procedural3d::Generators3DClient::Relief& value) {
        lua_createtable(L, 0, 2);
        haylen::lua::Stack::push(L, value.amplitude);
        lua_setfield(L, -2, "amplitude");
        pushProcedural3dGenerators3DNoise(L, value.noise);
        lua_setfield(L, -2, "noise");
    }

    static void pushProcedural3dGenerators3DRoof(lua_State* L, const haylen::procedural3d::Generators3DClient::Roof& value) {
        lua_createtable(L, 0, 6);
        haylen::lua::Stack::push(L, value.shape);
        lua_setfield(L, -2, "shape");
        haylen::lua::Stack::push(L, value.parapetHeight);
        lua_setfield(L, -2, "parapetHeight");
        haylen::lua::Stack::push(L, value.parapetWidth);
        lua_setfield(L, -2, "parapetWidth");
        haylen::lua::Stack::push(L, value.pitch);
        lua_setfield(L, -2, "pitch");
        haylen::lua::Stack::push(L, value.overhang);
        lua_setfield(L, -2, "overhang");
        haylen::lua::Stack::push(L, value.thickness);
        lua_setfield(L, -2, "thickness");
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

    static void pushProcedural3dGenerators3DSurfaceOptions(lua_State* L, const haylen::procedural3d::Generators3DClient::SurfaceOptions& value) {
        lua_createtable(L, 0, 4);
        haylen::lua::Stack::push(L, value.method);
        lua_setfield(L, -2, "method");
        haylen::lua::Stack::push(L, value.level);
        lua_setfield(L, -2, "level");
        haylen::lua::Stack::push(L, value.limited);
        lua_setfield(L, -2, "limited");
        haylen::lua::Stack::push(L, value.region);
        lua_setfield(L, -2, "region");
    }

    static void pushProcedural3dGenerators3DThickness(lua_State* L, const haylen::procedural3d::Generators3DClient::Thickness& value) {
        lua_createtable(L, 0, 3);
        haylen::lua::Stack::push(L, value.tipRadius);
        lua_setfield(L, -2, "tipRadius");
        haylen::lua::Stack::push(L, value.exponent);
        lua_setfield(L, -2, "exponent");
        haylen::lua::Stack::push(L, value.taper);
        lua_setfield(L, -2, "taper");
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

    static void pushProcedural3dGenerators3DTree(lua_State* L, const haylen::procedural3d::Generators3DClient::Tree& value) {
        lua_createtable(L, 0, 2);
        pushProcedural3dGenerators3DTreeNodeList(L, value.nodes);
        lua_setfield(L, -2, "nodes");
        pushProcedural3dGenerators3DTreeLeafList(L, value.leaves);
        lua_setfield(L, -2, "leaves");
    }

    static void pushProcedural3dGenerators3DTreeLeaf(lua_State* L, const haylen::procedural3d::Generators3DClient::TreeLeaf& value) {
        lua_createtable(L, 0, 2);
        haylen::lua::Stack::push(L, value.node);
        lua_setfield(L, -2, "node");
        haylen::lua::Stack::push(L, value.direction);
        lua_setfield(L, -2, "direction");
    }

    static void pushProcedural3dGenerators3DTreeLeafList(lua_State* L, std::span<const HaylenProcedural3DGenerators3DTreeLeaf> items) {
        lua_createtable(L, static_cast<int>(items.size()), 0);
        for (std::size_t position = 0; position < items.size(); ++position) {
            pushProcedural3dGenerators3DTreeLeaf(L, haylen::procedural3d::Generators3DClient::TreeLeaf::fromC(items[position]));
            lua_rawseti(L, -2, static_cast<lua_Integer>(position + 1));
        }
    }

    static void pushProcedural3dGenerators3DTreeMeshOptions(lua_State* L, const haylen::procedural3d::Generators3DClient::TreeMeshOptions& value) {
        lua_createtable(L, 0, 5);
        haylen::lua::Stack::push(L, value.sides);
        lua_setfield(L, -2, "sides");
        haylen::lua::Stack::push(L, value.minRadius);
        lua_setfield(L, -2, "minRadius");
        haylen::lua::Stack::push(L, value.barkLength);
        lua_setfield(L, -2, "barkLength");
        pushProcedural3dGenerators3DLeaves(L, value.leaves);
        lua_setfield(L, -2, "leaves");
        haylen::lua::Stack::push(L, value.seed);
        lua_setfield(L, -2, "seed");
    }

    static void pushProcedural3dGenerators3DTreeNode(lua_State* L, const haylen::procedural3d::Generators3DClient::TreeNode& value) {
        lua_createtable(L, 0, 4);
        haylen::lua::Stack::push(L, value.position);
        lua_setfield(L, -2, "position");
        haylen::lua::Stack::push(L, value.hasParent);
        lua_setfield(L, -2, "hasParent");
        haylen::lua::Stack::push(L, value.parent);
        lua_setfield(L, -2, "parent");
        haylen::lua::Stack::push(L, value.radius);
        lua_setfield(L, -2, "radius");
    }

    static void pushProcedural3dGenerators3DTreeNodeList(lua_State* L, std::span<const HaylenProcedural3DGenerators3DTreeNode> items) {
        lua_createtable(L, static_cast<int>(items.size()), 0);
        for (std::size_t position = 0; position < items.size(); ++position) {
            pushProcedural3dGenerators3DTreeNode(L, haylen::procedural3d::Generators3DClient::TreeNode::fromC(items[position]));
            lua_rawseti(L, -2, static_cast<lua_Integer>(position + 1));
        }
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

    static void pushProcedural3dGenerators3DWindows(lua_State* L, const haylen::procedural3d::Generators3DClient::Windows& value) {
        lua_createtable(L, 0, 6);
        haylen::lua::Stack::push(L, value.size);
        lua_setfield(L, -2, "size");
        haylen::lua::Stack::push(L, value.sill);
        lua_setfield(L, -2, "sill");
        haylen::lua::Stack::push(L, value.spacing);
        lua_setfield(L, -2, "spacing");
        haylen::lua::Stack::push(L, value.margin);
        lua_setfield(L, -2, "margin");
        haylen::lua::Stack::push(L, value.depth);
        lua_setfield(L, -2, "depth");
        haylen::lua::Stack::push(L, value.groundFloor);
        lua_setfield(L, -2, "groundFloor");
    }

    static void pushStringList(lua_State* L, std::span<const HaylenString> items) {
        lua_createtable(L, static_cast<int>(items.size()), 0);
        for (std::size_t position = 0; position < items.size(); ++position) {
            haylen::lua::Stack::push(L, haylen::core::ContractValues::fromC(items[position]));
            lua_rawseti(L, -2, static_cast<lua_Integer>(position + 1));
        }
    }

    static void pushVec2List(lua_State* L, std::span<const HaylenVec2> items) {
        lua_createtable(L, static_cast<int>(items.size()), 0);
        for (std::size_t position = 0; position < items.size(); ++position) {
            haylen::lua::Stack::push(L, haylen::core::ContractValues::fromC(items[position]));
            lua_rawseti(L, -2, static_cast<lua_Integer>(position + 1));
        }
    }

    static void pushVec3List(lua_State* L, std::span<const HaylenVec3> items) {
        lua_createtable(L, static_cast<int>(items.size()), 0);
        for (std::size_t position = 0; position < items.size(); ++position) {
            haylen::lua::Stack::push(L, haylen::core::ContractValues::fromC(items[position]));
            lua_rawseti(L, -2, static_cast<lua_Integer>(position + 1));
        }
    }

    [[nodiscard]] static std::span<const HaylenColor> readColorList(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        const auto count = static_cast<std::size_t>(luaL_len(L, table));
        const std::span<HaylenColor> items = storage.makeItems<HaylenColor>(count);
        for (std::size_t position = 0; position < count; ++position) {
            haylen::lua::ContractValues::readItem(L, table, position + 1, [&] { items[position] = haylen::core::ContractValues::toC(haylen::lua::Stack::read<haylen::math::Color>(L, -1)); });
        }
        return items;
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

    [[nodiscard]] static haylen::procedural3d::Generators3DClient::Built readProcedural3dGenerators3DBuilt(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::procedural3d::Generators3DClient::Built result;
        haylen::lua::ContractValues::readField(L, table, "outcome", [&] { result.outcome = haylen::lua::Stack::read<haylen::procedural3d::Generators3DClient::Outcome>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "geometry", [&] { result.geometry = readProcedural3dGenerators3DGeometry(L, -1, storage); });
        haylen::lua::ContractValues::readField(L, table, "message", [&] { result.message = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, -1)); });
        return result;
    }

    [[nodiscard]] static haylen::procedural3d::Generators3DClient::CityBlock readProcedural3dGenerators3DCityBlock(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::procedural3d::Generators3DClient::CityBlock result;
        haylen::lua::ContractValues::readField(L, table, "outline", [&] { result.outline = readVec2List(L, -1, storage); });
        haylen::lua::ContractValues::readField(L, table, "yard", [&] { result.yard = readVec2List(L, -1, storage); });
        return result;
    }

    [[nodiscard]] static std::span<const HaylenProcedural3DGenerators3DCityBlock> readProcedural3dGenerators3DCityBlockList(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        const auto count = static_cast<std::size_t>(luaL_len(L, table));
        const std::span<HaylenProcedural3DGenerators3DCityBlock> items = storage.makeItems<HaylenProcedural3DGenerators3DCityBlock>(count);
        const std::span<haylen::procedural3d::Generators3DClient::CityBlock> values = storage.makeItems<haylen::procedural3d::Generators3DClient::CityBlock>(count);
        for (std::size_t position = 0; position < count; ++position) {
            haylen::lua::ContractValues::readItem(L, table, position + 1, [&] { values[position] = readProcedural3dGenerators3DCityBlock(L, -1, storage); });
            items[position] = haylen::procedural3d::Generators3DClient::CityBlock::toC(values[position]);
        }
        return items;
    }

    [[nodiscard]] static haylen::procedural3d::Generators3DClient::CityLot readProcedural3dGenerators3DCityLot(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::procedural3d::Generators3DClient::CityLot result;
        haylen::lua::ContractValues::readField(L, table, "outline", [&] { result.outline = readVec2List(L, -1, storage); });
        haylen::lua::ContractValues::readField(L, table, "block", [&] { result.block = haylen::lua::Stack::read<std::uint32_t>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "front", [&] { result.front = haylen::lua::Stack::read<std::uint32_t>(L, -1); });
        return result;
    }

    [[nodiscard]] static std::span<const HaylenProcedural3DGenerators3DCityLot> readProcedural3dGenerators3DCityLotList(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        const auto count = static_cast<std::size_t>(luaL_len(L, table));
        const std::span<HaylenProcedural3DGenerators3DCityLot> items = storage.makeItems<HaylenProcedural3DGenerators3DCityLot>(count);
        const std::span<haylen::procedural3d::Generators3DClient::CityLot> values = storage.makeItems<haylen::procedural3d::Generators3DClient::CityLot>(count);
        for (std::size_t position = 0; position < count; ++position) {
            haylen::lua::ContractValues::readItem(L, table, position + 1, [&] { values[position] = readProcedural3dGenerators3DCityLot(L, -1, storage); });
            items[position] = haylen::procedural3d::Generators3DClient::CityLot::toC(values[position]);
        }
        return items;
    }

    [[nodiscard]] static haylen::procedural3d::Generators3DClient::CityStreet readProcedural3dGenerators3DCityStreet(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::procedural3d::Generators3DClient::CityStreet result;
        haylen::lua::ContractValues::readField(L, table, "from", [&] { result.from = haylen::lua::Stack::read<haylen::math::Vec2>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "to", [&] { result.to = haylen::lua::Stack::read<haylen::math::Vec2>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "width", [&] { result.width = haylen::lua::Stack::read<float>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "outline", [&] { result.outline = readVec2List(L, -1, storage); });
        return result;
    }

    [[nodiscard]] static std::span<const HaylenProcedural3DGenerators3DCityStreet> readProcedural3dGenerators3DCityStreetList(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        const auto count = static_cast<std::size_t>(luaL_len(L, table));
        const std::span<HaylenProcedural3DGenerators3DCityStreet> items = storage.makeItems<HaylenProcedural3DGenerators3DCityStreet>(count);
        const std::span<haylen::procedural3d::Generators3DClient::CityStreet> values = storage.makeItems<haylen::procedural3d::Generators3DClient::CityStreet>(count);
        for (std::size_t position = 0; position < count; ++position) {
            haylen::lua::ContractValues::readItem(L, table, position + 1, [&] { values[position] = readProcedural3dGenerators3DCityStreet(L, -1, storage); });
            items[position] = haylen::procedural3d::Generators3DClient::CityStreet::toC(values[position]);
        }
        return items;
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

    [[nodiscard]] static haylen::procedural3d::Generators3DClient::Edited readProcedural3dGenerators3DEdited(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::procedural3d::Generators3DClient::Edited result;
        haylen::lua::ContractValues::readField(L, table, "outcome", [&] { result.outcome = haylen::lua::Stack::read<haylen::procedural3d::Generators3DClient::Outcome>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "values", [&] { result.values = readF32List(L, -1, storage); });
        haylen::lua::ContractValues::readField(L, table, "colors", [&] { result.colors = readColorList(L, -1, storage); });
        haylen::lua::ContractValues::readField(L, table, "changed", [&] { result.changed = haylen::lua::Stack::read<bool>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "bounds", [&] { result.bounds = haylen::lua::Stack::read<haylen::math::Box3D>(L, -1); });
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

    [[nodiscard]] static haylen::procedural3d::Generators3DClient::Geometry readProcedural3dGenerators3DGeometry(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::procedural3d::Generators3DClient::Geometry result;
        haylen::lua::ContractValues::readField(L, table, "positions", [&] { result.positions = readVec3List(L, -1, storage); });
        haylen::lua::ContractValues::readField(L, table, "normals", [&] { result.normals = readVec3List(L, -1, storage); });
        haylen::lua::ContractValues::readField(L, table, "uvs", [&] { result.uvs = readVec2List(L, -1, storage); });
        haylen::lua::ContractValues::readField(L, table, "colors", [&] { result.colors = readColorList(L, -1, storage); });
        haylen::lua::ContractValues::readField(L, table, "indices", [&] { result.indices = readU32List(L, -1, storage); });
        haylen::lua::ContractValues::readField(L, table, "groups", [&] { result.groups = readProcedural3dGenerators3DGroupList(L, -1, storage); });
        return result;
    }

    [[nodiscard]] static haylen::procedural3d::Generators3DClient::Group readProcedural3dGenerators3DGroup(lua_State* L, int index) {
        haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::procedural3d::Generators3DClient::Group result;
        haylen::lua::ContractValues::readField(L, table, "firstIndex", [&] { result.firstIndex = haylen::lua::Stack::read<std::uint32_t>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "indexCount", [&] { result.indexCount = haylen::lua::Stack::read<std::uint32_t>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "material", [&] { result.material = haylen::lua::Stack::read<std::uint32_t>(L, -1); });
        return result;
    }

    [[nodiscard]] static std::span<const HaylenProcedural3DGenerators3DGroup> readProcedural3dGenerators3DGroupList(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        const auto count = static_cast<std::size_t>(luaL_len(L, table));
        const std::span<HaylenProcedural3DGenerators3DGroup> items = storage.makeItems<HaylenProcedural3DGenerators3DGroup>(count);
        const std::span<haylen::procedural3d::Generators3DClient::Group> values = storage.makeItems<haylen::procedural3d::Generators3DClient::Group>(count);
        for (std::size_t position = 0; position < count; ++position) {
            haylen::lua::ContractValues::readItem(L, table, position + 1, [&] { values[position] = readProcedural3dGenerators3DGroup(L, -1); });
            items[position] = haylen::procedural3d::Generators3DClient::Group::toC(values[position]);
        }
        return items;
    }

    [[nodiscard]] static haylen::procedural3d::Generators3DClient::Grown readProcedural3dGenerators3DGrown(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::procedural3d::Generators3DClient::Grown result;
        haylen::lua::ContractValues::readField(L, table, "outcome", [&] { result.outcome = haylen::lua::Stack::read<haylen::procedural3d::Generators3DClient::Outcome>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "tree", [&] { result.tree = readProcedural3dGenerators3DTree(L, -1, storage); });
        haylen::lua::ContractValues::readField(L, table, "message", [&] { result.message = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, -1)); });
        return result;
    }

    [[nodiscard]] static haylen::procedural3d::Generators3DClient::Planned readProcedural3dGenerators3DPlanned(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::procedural3d::Generators3DClient::Planned result;
        haylen::lua::ContractValues::readField(L, table, "outcome", [&] { result.outcome = haylen::lua::Stack::read<haylen::procedural3d::Generators3DClient::Outcome>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "streets", [&] { result.streets = readProcedural3dGenerators3DCityStreetList(L, -1, storage); });
        haylen::lua::ContractValues::readField(L, table, "blocks", [&] { result.blocks = readProcedural3dGenerators3DCityBlockList(L, -1, storage); });
        haylen::lua::ContractValues::readField(L, table, "lots", [&] { result.lots = readProcedural3dGenerators3DCityLotList(L, -1, storage); });
        haylen::lua::ContractValues::readField(L, table, "ground", [&] { result.ground = readProcedural3dGenerators3DGeometry(L, -1, storage); });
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

    [[nodiscard]] static haylen::procedural3d::Generators3DClient::Tree readProcedural3dGenerators3DTree(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::procedural3d::Generators3DClient::Tree result;
        haylen::lua::ContractValues::readField(L, table, "nodes", [&] { result.nodes = readProcedural3dGenerators3DTreeNodeList(L, -1, storage); });
        haylen::lua::ContractValues::readField(L, table, "leaves", [&] { result.leaves = readProcedural3dGenerators3DTreeLeafList(L, -1, storage); });
        return result;
    }

    [[nodiscard]] static haylen::procedural3d::Generators3DClient::TreeLeaf readProcedural3dGenerators3DTreeLeaf(lua_State* L, int index) {
        haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::procedural3d::Generators3DClient::TreeLeaf result;
        haylen::lua::ContractValues::readField(L, table, "node", [&] { result.node = haylen::lua::Stack::read<std::uint32_t>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "direction", [&] { result.direction = haylen::lua::Stack::read<haylen::math::Vec3>(L, -1); });
        return result;
    }

    [[nodiscard]] static std::span<const HaylenProcedural3DGenerators3DTreeLeaf> readProcedural3dGenerators3DTreeLeafList(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        const auto count = static_cast<std::size_t>(luaL_len(L, table));
        const std::span<HaylenProcedural3DGenerators3DTreeLeaf> items = storage.makeItems<HaylenProcedural3DGenerators3DTreeLeaf>(count);
        const std::span<haylen::procedural3d::Generators3DClient::TreeLeaf> values = storage.makeItems<haylen::procedural3d::Generators3DClient::TreeLeaf>(count);
        for (std::size_t position = 0; position < count; ++position) {
            haylen::lua::ContractValues::readItem(L, table, position + 1, [&] { values[position] = readProcedural3dGenerators3DTreeLeaf(L, -1); });
            items[position] = haylen::procedural3d::Generators3DClient::TreeLeaf::toC(values[position]);
        }
        return items;
    }

    [[nodiscard]] static haylen::procedural3d::Generators3DClient::TreeNode readProcedural3dGenerators3DTreeNode(lua_State* L, int index) {
        haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::procedural3d::Generators3DClient::TreeNode result;
        haylen::lua::ContractValues::readField(L, table, "position", [&] { result.position = haylen::lua::Stack::read<haylen::math::Vec3>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "hasParent", [&] { result.hasParent = haylen::lua::Stack::read<bool>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "parent", [&] { result.parent = haylen::lua::Stack::read<std::uint32_t>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "radius", [&] { result.radius = haylen::lua::Stack::read<float>(L, -1); });
        return result;
    }

    [[nodiscard]] static std::span<const HaylenProcedural3DGenerators3DTreeNode> readProcedural3dGenerators3DTreeNodeList(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        const auto count = static_cast<std::size_t>(luaL_len(L, table));
        const std::span<HaylenProcedural3DGenerators3DTreeNode> items = storage.makeItems<HaylenProcedural3DGenerators3DTreeNode>(count);
        const std::span<haylen::procedural3d::Generators3DClient::TreeNode> values = storage.makeItems<haylen::procedural3d::Generators3DClient::TreeNode>(count);
        for (std::size_t position = 0; position < count; ++position) {
            haylen::lua::ContractValues::readItem(L, table, position + 1, [&] { values[position] = readProcedural3dGenerators3DTreeNode(L, -1); });
            items[position] = haylen::procedural3d::Generators3DClient::TreeNode::toC(values[position]);
        }
        return items;
    }

    [[nodiscard]] static std::span<const uint32_t> readU32List(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        const auto count = static_cast<std::size_t>(luaL_len(L, table));
        const std::span<uint32_t> items = storage.makeItems<uint32_t>(count);
        for (std::size_t position = 0; position < count; ++position) {
            haylen::lua::ContractValues::readItem(L, table, position + 1, [&] { items[position] = haylen::lua::Stack::read<std::uint32_t>(L, -1); });
        }
        return items;
    }

    [[nodiscard]] static std::span<const HaylenVec2> readVec2List(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        const auto count = static_cast<std::size_t>(luaL_len(L, table));
        const std::span<HaylenVec2> items = storage.makeItems<HaylenVec2>(count);
        for (std::size_t position = 0; position < count; ++position) {
            haylen::lua::ContractValues::readItem(L, table, position + 1, [&] { items[position] = haylen::core::ContractValues::toC(haylen::lua::Stack::read<haylen::math::Vec2>(L, -1)); });
        }
        return items;
    }

    [[nodiscard]] static std::span<const HaylenVec3> readVec3List(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        const auto count = static_cast<std::size_t>(luaL_len(L, table));
        const std::span<HaylenVec3> items = storage.makeItems<HaylenVec3>(count);
        for (std::size_t position = 0; position < count; ++position) {
            haylen::lua::ContractValues::readItem(L, table, position + 1, [&] { items[position] = haylen::core::ContractValues::toC(haylen::lua::Stack::read<haylen::math::Vec3>(L, -1)); });
        }
        return items;
    }
};

} // namespace haylen::lua::procedural3d
