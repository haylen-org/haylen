// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `fc5a9e78352b29440dccec89eff2c150a03ea8dd6a68d86c80f2aa4884e3c63f`.
#pragma once

#include <array>
#include <cstddef>
#include <lua.hpp>
#include <span>

#include "haylen/3d/procedural/Generators3DClient.hpp"
#include "haylen/core/ContractStruct.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/TypeConverter.hpp"

namespace haylen::lua::procedural3d {

// The client of the service `haylen.procedural3d.Generators3D` for scripts, a userdata whose methods call the functions of the object that the C++ layer handed over. The generators of 3D worlds: ground that rain and slides wear, boxes of tiles that fit together, boxes of blocks, buildings, cities, plants, trees and solids that shapes join and cut, with their meshes as plain lists of vertices and triangles. The work runs on the workers of the task pool, and each call answers once through its callback on the frame thread, unless its owner ended before. The same options and the same seed make the same world on every platform.
class Generators3DClientBinding final {
  public:
    static constexpr const char* kMetatable = "haylen.procedural3d.Generators3D";

    // The methods of the client, which `lua::ContractClients::install` puts in its metatable.
    [[nodiscard]] static const luaL_Reg* getMethods() noexcept {
        static constexpr std::array<luaL_Reg, 12> methods{{
            {"erode", &erode},
            {"collapseTiles", &collapseTiles},
            {"fillBlocks", &fillBlocks},
            {"meshBuilding", &meshBuilding},
            {"planCity", &planCity},
            {"growPlant", &growPlant},
            {"growTree", &growTree},
            {"meshTree", &meshTree},
            {"meshBlocks", &meshBlocks},
            {"editField", &editField},
            {"meshSurface", &meshSurface},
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
            const auto eroded = haylen::lua::ContractValues::readCallback(L, 5, &pushCProcedural3dGenerators3DEroded, storage);
            storage.handCallbacks();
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
            const auto collapsed = haylen::lua::ContractValues::readCallback(L, 5, &pushCProcedural3dGenerators3DCollapsed, storage);
            storage.handCallbacks();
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
            const auto filled = haylen::lua::ContractValues::readCallback(L, 5, &pushCProcedural3dGenerators3DFilled, storage);
            storage.handCallbacks();
            client.fillBlocks(ground, options, owner, filled);
            return 0;
        });
        // clang-format on
    }

    static int meshBuilding(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::procedural3d::Generators3DClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto options = readProcedural3dGenerators3DBuildingOptions(L, 2, storage);
            const auto owner = haylen::lua::ContractValues::readOwner(L, 3);
            const auto built = haylen::lua::ContractValues::readCallback(L, 4, &pushCProcedural3dGenerators3DBuilt, storage);
            storage.handCallbacks();
            client.meshBuilding(options, owner, built);
            return 0;
        });
        // clang-format on
    }

    static int planCity(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::procedural3d::Generators3DClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto options = readProcedural3dGenerators3DCityOptions(L, 2, storage);
            const auto owner = haylen::lua::ContractValues::readOwner(L, 3);
            const auto planned = haylen::lua::ContractValues::readCallback(L, 4, &pushCProcedural3dGenerators3DPlanned, storage);
            storage.handCallbacks();
            client.planCity(options, owner, planned);
            return 0;
        });
        // clang-format on
    }

    static int growPlant(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::procedural3d::Generators3DClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto options = readProcedural3dGenerators3DPlantOptions(L, 2, storage);
            const auto owner = haylen::lua::ContractValues::readOwner(L, 3);
            const auto grown = haylen::lua::ContractValues::readCallback(L, 4, &pushCProcedural3dGenerators3DGrown, storage);
            storage.handCallbacks();
            client.growPlant(options, owner, grown);
            return 0;
        });
        // clang-format on
    }

    static int growTree(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::procedural3d::Generators3DClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto options = readProcedural3dGenerators3DCrownOptions(L, 2, storage);
            const auto owner = haylen::lua::ContractValues::readOwner(L, 3);
            const auto grown = haylen::lua::ContractValues::readCallback(L, 4, &pushCProcedural3dGenerators3DGrown, storage);
            storage.handCallbacks();
            client.growTree(options, owner, grown);
            return 0;
        });
        // clang-format on
    }

    static int meshTree(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::procedural3d::Generators3DClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto tree = readProcedural3dGenerators3DTree(L, 2, storage);
            const auto options = readProcedural3dGenerators3DTreeMeshOptions(L, 3);
            const auto owner = haylen::lua::ContractValues::readOwner(L, 4);
            const auto built = haylen::lua::ContractValues::readCallback(L, 5, &pushCProcedural3dGenerators3DBuilt, storage);
            storage.handCallbacks();
            client.meshTree(tree, options, owner, built);
            return 0;
        });
        // clang-format on
    }

    static int meshBlocks(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::procedural3d::Generators3DClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto blocks = readProcedural3dGenerators3DBlocks(L, 2, storage);
            const auto options = readProcedural3dGenerators3DBlockMeshOptions(L, 3, storage);
            const auto owner = haylen::lua::ContractValues::readOwner(L, 4);
            const auto built = haylen::lua::ContractValues::readCallback(L, 5, &pushCProcedural3dGenerators3DBuilt, storage);
            storage.handCallbacks();
            client.meshBlocks(blocks, options, owner, built);
            return 0;
        });
        // clang-format on
    }

    static int editField(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::procedural3d::Generators3DClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto field = readProcedural3dGenerators3DField(L, 2, storage);
            const auto edits = readProcedural3dGenerators3DFieldEditList(L, 3, storage);
            const auto owner = haylen::lua::ContractValues::readOwner(L, 4);
            const auto edited = haylen::lua::ContractValues::readCallback(L, 5, &pushCProcedural3dGenerators3DEdited, storage);
            storage.handCallbacks();
            client.editField(field, edits, owner, edited);
            return 0;
        });
        // clang-format on
    }

    static int meshSurface(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::procedural3d::Generators3DClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto field = readProcedural3dGenerators3DField(L, 2, storage);
            const auto options = readProcedural3dGenerators3DSurfaceOptions(L, 3);
            const auto owner = haylen::lua::ContractValues::readOwner(L, 4);
            const auto built = haylen::lua::ContractValues::readCallback(L, 5, &pushCProcedural3dGenerators3DBuilt, storage);
            storage.handCallbacks();
            client.meshSurface(field, options, owner, built);
            return 0;
        });
        // clang-format on
    }

    static void pushCProcedural3dGenerators3DBuilt(lua_State* L, const void* value) {
        pushProcedural3dGenerators3DBuilt(L, haylen::core::ContractStruct::read<haylen::procedural3d::Generators3DClient::Built>(value));
    }

    static void pushCProcedural3dGenerators3DCollapsed(lua_State* L, const void* value) {
        pushProcedural3dGenerators3DCollapsed(L, haylen::core::ContractStruct::read<haylen::procedural3d::Generators3DClient::Collapsed>(value));
    }

    static void pushCProcedural3dGenerators3DEdited(lua_State* L, const void* value) {
        pushProcedural3dGenerators3DEdited(L, haylen::core::ContractStruct::read<haylen::procedural3d::Generators3DClient::Edited>(value));
    }

    static void pushCProcedural3dGenerators3DEroded(lua_State* L, const void* value) {
        pushProcedural3dGenerators3DEroded(L, haylen::core::ContractStruct::read<haylen::procedural3d::Generators3DClient::Eroded>(value));
    }

    static void pushCProcedural3dGenerators3DFilled(lua_State* L, const void* value) {
        pushProcedural3dGenerators3DFilled(L, haylen::core::ContractStruct::read<haylen::procedural3d::Generators3DClient::Filled>(value));
    }

    static void pushCProcedural3dGenerators3DGrown(lua_State* L, const void* value) {
        pushProcedural3dGenerators3DGrown(L, haylen::core::ContractStruct::read<haylen::procedural3d::Generators3DClient::Grown>(value));
    }

    static void pushCProcedural3dGenerators3DPlanned(lua_State* L, const void* value) {
        pushProcedural3dGenerators3DPlanned(L, haylen::core::ContractStruct::read<haylen::procedural3d::Generators3DClient::Planned>(value));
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

    static void pushProcedural3dGenerators3DBuilt(lua_State* L, const haylen::procedural3d::Generators3DClient::Built& value) {
        lua_createtable(L, 0, 3);
        haylen::lua::Stack::push(L, value.outcome);
        lua_setfield(L, -2, "outcome");
        pushProcedural3dGenerators3DGeometry(L, value.geometry);
        lua_setfield(L, -2, "geometry");
        haylen::lua::Stack::push(L, value.message);
        lua_setfield(L, -2, "message");
    }

    static void pushProcedural3dGenerators3DCityBlock(lua_State* L, const haylen::procedural3d::Generators3DClient::CityBlock& value) {
        lua_createtable(L, 0, 2);
        pushVec2List(L, value.outline);
        lua_setfield(L, -2, "outline");
        pushVec2List(L, value.yard);
        lua_setfield(L, -2, "yard");
    }

    static void pushProcedural3dGenerators3DCityBlockList(lua_State* L, std::span<const HaylenProcedural3DGenerators3DCityBlock> items) {
        lua_createtable(L, static_cast<int>(items.size()), 0);
        for (std::size_t position = 0; position < items.size(); ++position) {
            pushProcedural3dGenerators3DCityBlock(L, haylen::procedural3d::Generators3DClient::CityBlock::fromC(items[position]));
            lua_rawseti(L, -2, static_cast<lua_Integer>(position + 1));
        }
    }

    static void pushProcedural3dGenerators3DCityLot(lua_State* L, const haylen::procedural3d::Generators3DClient::CityLot& value) {
        lua_createtable(L, 0, 3);
        pushVec2List(L, value.outline);
        lua_setfield(L, -2, "outline");
        haylen::lua::Stack::push(L, value.block);
        lua_setfield(L, -2, "block");
        haylen::lua::Stack::push(L, value.front);
        lua_setfield(L, -2, "front");
    }

    static void pushProcedural3dGenerators3DCityLotList(lua_State* L, std::span<const HaylenProcedural3DGenerators3DCityLot> items) {
        lua_createtable(L, static_cast<int>(items.size()), 0);
        for (std::size_t position = 0; position < items.size(); ++position) {
            pushProcedural3dGenerators3DCityLot(L, haylen::procedural3d::Generators3DClient::CityLot::fromC(items[position]));
            lua_rawseti(L, -2, static_cast<lua_Integer>(position + 1));
        }
    }

    static void pushProcedural3dGenerators3DCityStreet(lua_State* L, const haylen::procedural3d::Generators3DClient::CityStreet& value) {
        lua_createtable(L, 0, 4);
        haylen::lua::Stack::push(L, value.from);
        lua_setfield(L, -2, "from");
        haylen::lua::Stack::push(L, value.to);
        lua_setfield(L, -2, "to");
        haylen::lua::Stack::push(L, value.width);
        lua_setfield(L, -2, "width");
        pushVec2List(L, value.outline);
        lua_setfield(L, -2, "outline");
    }

    static void pushProcedural3dGenerators3DCityStreetList(lua_State* L, std::span<const HaylenProcedural3DGenerators3DCityStreet> items) {
        lua_createtable(L, static_cast<int>(items.size()), 0);
        for (std::size_t position = 0; position < items.size(); ++position) {
            pushProcedural3dGenerators3DCityStreet(L, haylen::procedural3d::Generators3DClient::CityStreet::fromC(items[position]));
            lua_rawseti(L, -2, static_cast<lua_Integer>(position + 1));
        }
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

    static void pushProcedural3dGenerators3DEdited(lua_State* L, const haylen::procedural3d::Generators3DClient::Edited& value) {
        lua_createtable(L, 0, 6);
        haylen::lua::Stack::push(L, value.outcome);
        lua_setfield(L, -2, "outcome");
        pushF32List(L, value.values);
        lua_setfield(L, -2, "values");
        pushColorList(L, value.colors);
        lua_setfield(L, -2, "colors");
        haylen::lua::Stack::push(L, value.changed);
        lua_setfield(L, -2, "changed");
        haylen::lua::Stack::push(L, value.bounds);
        lua_setfield(L, -2, "bounds");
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

    static void pushProcedural3dGenerators3DGeometry(lua_State* L, const haylen::procedural3d::Generators3DClient::Geometry& value) {
        lua_createtable(L, 0, 6);
        pushVec3List(L, value.positions);
        lua_setfield(L, -2, "positions");
        pushVec3List(L, value.normals);
        lua_setfield(L, -2, "normals");
        pushVec2List(L, value.uvs);
        lua_setfield(L, -2, "uvs");
        pushColorList(L, value.colors);
        lua_setfield(L, -2, "colors");
        pushU32List(L, value.indices);
        lua_setfield(L, -2, "indices");
        pushProcedural3dGenerators3DGroupList(L, value.groups);
        lua_setfield(L, -2, "groups");
    }

    static void pushProcedural3dGenerators3DGroup(lua_State* L, const haylen::procedural3d::Generators3DClient::Group& value) {
        lua_createtable(L, 0, 3);
        haylen::lua::Stack::push(L, value.firstIndex);
        lua_setfield(L, -2, "firstIndex");
        haylen::lua::Stack::push(L, value.indexCount);
        lua_setfield(L, -2, "indexCount");
        haylen::lua::Stack::push(L, value.material);
        lua_setfield(L, -2, "material");
    }

    static void pushProcedural3dGenerators3DGroupList(lua_State* L, std::span<const HaylenProcedural3DGenerators3DGroup> items) {
        lua_createtable(L, static_cast<int>(items.size()), 0);
        for (std::size_t position = 0; position < items.size(); ++position) {
            pushProcedural3dGenerators3DGroup(L, haylen::procedural3d::Generators3DClient::Group::fromC(items[position]));
            lua_rawseti(L, -2, static_cast<lua_Integer>(position + 1));
        }
    }

    static void pushProcedural3dGenerators3DGrown(lua_State* L, const haylen::procedural3d::Generators3DClient::Grown& value) {
        lua_createtable(L, 0, 3);
        haylen::lua::Stack::push(L, value.outcome);
        lua_setfield(L, -2, "outcome");
        pushProcedural3dGenerators3DTree(L, value.tree);
        lua_setfield(L, -2, "tree");
        haylen::lua::Stack::push(L, value.message);
        lua_setfield(L, -2, "message");
    }

    static void pushProcedural3dGenerators3DPlanned(lua_State* L, const haylen::procedural3d::Generators3DClient::Planned& value) {
        lua_createtable(L, 0, 6);
        haylen::lua::Stack::push(L, value.outcome);
        lua_setfield(L, -2, "outcome");
        pushProcedural3dGenerators3DCityStreetList(L, value.streets);
        lua_setfield(L, -2, "streets");
        pushProcedural3dGenerators3DCityBlockList(L, value.blocks);
        lua_setfield(L, -2, "blocks");
        pushProcedural3dGenerators3DCityLotList(L, value.lots);
        lua_setfield(L, -2, "lots");
        pushProcedural3dGenerators3DGeometry(L, value.ground);
        lua_setfield(L, -2, "ground");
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

    static void pushU32List(lua_State* L, std::span<const uint32_t> items) {
        lua_createtable(L, static_cast<int>(items.size()), 0);
        for (std::size_t position = 0; position < items.size(); ++position) {
            haylen::lua::Stack::push(L, items[position]);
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

    [[nodiscard]] static haylen::procedural3d::Generators3DClient::Axes readProcedural3dGenerators3DAxes(lua_State* L, int index) {
        haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::procedural3d::Generators3DClient::Axes result;
        haylen::lua::ContractValues::readField(L, table, "x", [&] { result.x = haylen::lua::Stack::read<bool>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "y", [&] { result.y = haylen::lua::Stack::read<bool>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "z", [&] { result.z = haylen::lua::Stack::read<bool>(L, -1); });
        return result;
    }

    [[nodiscard]] static haylen::procedural3d::Generators3DClient::BlockKind readProcedural3dGenerators3DBlockKind(lua_State* L, int index) {
        haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::procedural3d::Generators3DClient::BlockKind result;
        haylen::lua::ContractValues::readField(L, table, "top", [&] { result.top = haylen::lua::Stack::read<std::uint32_t>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "side", [&] { result.side = haylen::lua::Stack::read<std::uint32_t>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "bottom", [&] { result.bottom = haylen::lua::Stack::read<std::uint32_t>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "color", [&] { result.color = haylen::lua::Stack::read<haylen::math::Color>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "transparent", [&] { result.transparent = haylen::lua::Stack::read<bool>(L, -1); });
        return result;
    }

    [[nodiscard]] static std::span<const HaylenProcedural3DGenerators3DBlockKind> readProcedural3dGenerators3DBlockKindList(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        const auto count = static_cast<std::size_t>(luaL_len(L, table));
        const std::span<HaylenProcedural3DGenerators3DBlockKind> items = storage.makeItems<HaylenProcedural3DGenerators3DBlockKind>(count);
        const std::span<haylen::procedural3d::Generators3DClient::BlockKind> values = storage.makeItems<haylen::procedural3d::Generators3DClient::BlockKind>(count);
        for (std::size_t position = 0; position < count; ++position) {
            haylen::lua::ContractValues::readItem(L, table, position + 1, [&] { values[position] = readProcedural3dGenerators3DBlockKind(L, -1); });
            items[position] = haylen::procedural3d::Generators3DClient::BlockKind::toC(values[position]);
        }
        return items;
    }

    [[nodiscard]] static haylen::procedural3d::Generators3DClient::BlockMeshOptions readProcedural3dGenerators3DBlockMeshOptions(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::procedural3d::Generators3DClient::BlockMeshOptions result;
        haylen::lua::ContractValues::readField(L, table, "x", [&] { result.x = haylen::lua::Stack::read<std::int32_t>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "y", [&] { result.y = haylen::lua::Stack::read<std::int32_t>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "z", [&] { result.z = haylen::lua::Stack::read<std::int32_t>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "spacing", [&] { result.spacing = haylen::lua::Stack::read<float>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "kinds", [&] { result.kinds = readProcedural3dGenerators3DBlockKindList(L, -1, storage); });
        haylen::lua::ContractValues::readField(L, table, "occlusion", [&] { result.occlusion = haylen::lua::Stack::read<float>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "merged", [&] { result.merged = haylen::lua::Stack::read<bool>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "bordered", [&] { result.bordered = haylen::lua::Stack::read<bool>(L, -1); });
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

    [[nodiscard]] static haylen::procedural3d::Generators3DClient::BuildingOptions readProcedural3dGenerators3DBuildingOptions(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::procedural3d::Generators3DClient::BuildingOptions result;
        haylen::lua::ContractValues::readField(L, table, "plan", [&] { result.plan = readProcedural3dGenerators3DOutlineList(L, -1, storage); });
        haylen::lua::ContractValues::readField(L, table, "floors", [&] { result.floors = haylen::lua::Stack::read<std::int32_t>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "floorHeight", [&] { result.floorHeight = haylen::lua::Stack::read<float>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "groundFloorHeight", [&] { result.groundFloorHeight = haylen::lua::Stack::read<float>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "windows", [&] { result.windows = readProcedural3dGenerators3DWindows(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "roof", [&] { result.roof = readProcedural3dGenerators3DRoof(L, -1); });
        return result;
    }

    [[nodiscard]] static haylen::procedural3d::Generators3DClient::CityOptions readProcedural3dGenerators3DCityOptions(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::procedural3d::Generators3DClient::CityOptions result;
        haylen::lua::ContractValues::readField(L, table, "outline", [&] { result.outline = readVec2List(L, -1, storage); });
        haylen::lua::ContractValues::readField(L, table, "blockArea", [&] { result.blockArea = haylen::lua::Stack::read<float>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "streetWidth", [&] { result.streetWidth = haylen::lua::Stack::read<float>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "avenueWidth", [&] { result.avenueWidth = haylen::lua::Stack::read<float>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "avenues", [&] { result.avenues = haylen::lua::Stack::read<std::int32_t>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "sidewalk", [&] { result.sidewalk = haylen::lua::Stack::read<float>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "lotArea", [&] { result.lotArea = haylen::lua::Stack::read<float>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "minLotWidth", [&] { result.minLotWidth = haylen::lua::Stack::read<float>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "variation", [&] { result.variation = haylen::lua::Stack::read<float>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "irregularity", [&] { result.irregularity = haylen::lua::Stack::read<float>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "seed", [&] { result.seed = haylen::lua::Stack::read<std::uint64_t>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "ground", [&] { result.ground = haylen::lua::Stack::read<bool>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "curb", [&] { result.curb = haylen::lua::Stack::read<float>(L, -1); });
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

    [[nodiscard]] static haylen::procedural3d::Generators3DClient::CrownOptions readProcedural3dGenerators3DCrownOptions(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::procedural3d::Generators3DClient::CrownOptions result;
        haylen::lua::ContractValues::readField(L, table, "crown", [&] { result.crown = haylen::lua::Stack::read<haylen::math::Box3D>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "shape", [&] { result.shape = haylen::lua::Stack::read<haylen::procedural3d::Generators3DClient::CrownShape>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "pointCount", [&] { result.pointCount = haylen::lua::Stack::read<std::int32_t>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "points", [&] { result.points = readVec3List(L, -1, storage); });
        haylen::lua::ContractValues::readField(L, table, "root", [&] { result.root = haylen::lua::Stack::read<haylen::math::Vec3>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "segmentLength", [&] { result.segmentLength = haylen::lua::Stack::read<float>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "influenceDistance", [&] { result.influenceDistance = haylen::lua::Stack::read<float>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "killDistance", [&] { result.killDistance = haylen::lua::Stack::read<float>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "lift", [&] { result.lift = haylen::lua::Stack::read<float>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "thickness", [&] { result.thickness = readProcedural3dGenerators3DThickness(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "seed", [&] { result.seed = haylen::lua::Stack::read<std::uint64_t>(L, -1); });
        return result;
    }

    [[nodiscard]] static haylen::procedural3d::Generators3DClient::ErosionOptions readProcedural3dGenerators3DErosionOptions(lua_State* L, int index) {
        haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::procedural3d::Generators3DClient::ErosionOptions result;
        haylen::lua::ContractValues::readField(L, table, "rain", [&] { result.rain = readProcedural3dGenerators3DRain(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "slides", [&] { result.slides = readProcedural3dGenerators3DSlides(L, -1); });
        return result;
    }

    [[nodiscard]] static haylen::procedural3d::Generators3DClient::Field readProcedural3dGenerators3DField(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::procedural3d::Generators3DClient::Field result;
        haylen::lua::ContractValues::readField(L, table, "width", [&] { result.width = haylen::lua::Stack::read<std::int32_t>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "height", [&] { result.height = haylen::lua::Stack::read<std::int32_t>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "depth", [&] { result.depth = haylen::lua::Stack::read<std::int32_t>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "spacing", [&] { result.spacing = haylen::lua::Stack::read<float>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "origin", [&] { result.origin = haylen::lua::Stack::read<haylen::math::Vec3>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "band", [&] { result.band = haylen::lua::Stack::read<float>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "values", [&] { result.values = readF32List(L, -1, storage); });
        haylen::lua::ContractValues::readField(L, table, "colors", [&] { result.colors = readColorList(L, -1, storage); });
        return result;
    }

    [[nodiscard]] static haylen::procedural3d::Generators3DClient::FieldEdit readProcedural3dGenerators3DFieldEdit(lua_State* L, int index) {
        haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::procedural3d::Generators3DClient::FieldEdit result;
        haylen::lua::ContractValues::readField(L, table, "operation", [&] { result.operation = haylen::lua::Stack::read<haylen::procedural3d::Generators3DClient::FieldOperation>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "shape", [&] { result.shape = readProcedural3dGenerators3DFieldShape(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "blend", [&] { result.blend = haylen::lua::Stack::read<float>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "painted", [&] { result.painted = haylen::lua::Stack::read<bool>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "color", [&] { result.color = haylen::lua::Stack::read<haylen::math::Color>(L, -1); });
        return result;
    }

    [[nodiscard]] static std::span<const HaylenProcedural3DGenerators3DFieldEdit> readProcedural3dGenerators3DFieldEditList(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        const auto count = static_cast<std::size_t>(luaL_len(L, table));
        const std::span<HaylenProcedural3DGenerators3DFieldEdit> items = storage.makeItems<HaylenProcedural3DGenerators3DFieldEdit>(count);
        const std::span<haylen::procedural3d::Generators3DClient::FieldEdit> values = storage.makeItems<haylen::procedural3d::Generators3DClient::FieldEdit>(count);
        for (std::size_t position = 0; position < count; ++position) {
            haylen::lua::ContractValues::readItem(L, table, position + 1, [&] { values[position] = readProcedural3dGenerators3DFieldEdit(L, -1); });
            items[position] = haylen::procedural3d::Generators3DClient::FieldEdit::toC(values[position]);
        }
        return items;
    }

    [[nodiscard]] static haylen::procedural3d::Generators3DClient::FieldShape readProcedural3dGenerators3DFieldShape(lua_State* L, int index) {
        haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::procedural3d::Generators3DClient::FieldShape result;
        haylen::lua::ContractValues::readField(L, table, "form", [&] { result.form = haylen::lua::Stack::read<haylen::procedural3d::Generators3DClient::FieldForm>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "center", [&] { result.center = haylen::lua::Stack::read<haylen::math::Vec3>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "rotation", [&] { result.rotation = haylen::lua::Stack::read<haylen::math::Quat>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "size", [&] { result.size = haylen::lua::Stack::read<haylen::math::Vec3>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "rounding", [&] { result.rounding = haylen::lua::Stack::read<float>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "radius", [&] { result.radius = haylen::lua::Stack::read<float>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "height", [&] { result.height = haylen::lua::Stack::read<float>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "tube", [&] { result.tube = haylen::lua::Stack::read<float>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "level", [&] { result.level = haylen::lua::Stack::read<float>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "relief", [&] { result.relief = readProcedural3dGenerators3DRelief(L, -1); });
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

    [[nodiscard]] static haylen::procedural3d::Generators3DClient::Leaves readProcedural3dGenerators3DLeaves(lua_State* L, int index) {
        haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::procedural3d::Generators3DClient::Leaves result;
        haylen::lua::ContractValues::readField(L, table, "cards", [&] { result.cards = haylen::lua::Stack::read<std::int32_t>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "size", [&] { result.size = haylen::lua::Stack::read<haylen::math::Vec2>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "spacing", [&] { result.spacing = haylen::lua::Stack::read<float>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "maxRadius", [&] { result.maxRadius = haylen::lua::Stack::read<float>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "tilt", [&] { result.tilt = haylen::lua::Stack::read<float>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "variation", [&] { result.variation = haylen::lua::Stack::read<float>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "roundness", [&] { result.roundness = haylen::lua::Stack::read<float>(L, -1); });
        return result;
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

    [[nodiscard]] static haylen::procedural3d::Generators3DClient::Outline readProcedural3dGenerators3DOutline(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::procedural3d::Generators3DClient::Outline result;
        haylen::lua::ContractValues::readField(L, table, "points", [&] { result.points = readVec2List(L, -1, storage); });
        return result;
    }

    [[nodiscard]] static std::span<const HaylenProcedural3DGenerators3DOutline> readProcedural3dGenerators3DOutlineList(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        const auto count = static_cast<std::size_t>(luaL_len(L, table));
        const std::span<HaylenProcedural3DGenerators3DOutline> items = storage.makeItems<HaylenProcedural3DGenerators3DOutline>(count);
        const std::span<haylen::procedural3d::Generators3DClient::Outline> values = storage.makeItems<haylen::procedural3d::Generators3DClient::Outline>(count);
        for (std::size_t position = 0; position < count; ++position) {
            haylen::lua::ContractValues::readItem(L, table, position + 1, [&] { values[position] = readProcedural3dGenerators3DOutline(L, -1, storage); });
            items[position] = haylen::procedural3d::Generators3DClient::Outline::toC(values[position]);
        }
        return items;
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

    [[nodiscard]] static haylen::procedural3d::Generators3DClient::PlantOptions readProcedural3dGenerators3DPlantOptions(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::procedural3d::Generators3DClient::PlantOptions result;
        haylen::lua::ContractValues::readField(L, table, "axiom", [&] { result.axiom = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, -1)); });
        haylen::lua::ContractValues::readField(L, table, "rules", [&] { result.rules = readProcedural3dGenerators3DPlantRuleList(L, -1, storage); });
        haylen::lua::ContractValues::readField(L, table, "rounds", [&] { result.rounds = haylen::lua::Stack::read<std::int32_t>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "angle", [&] { result.angle = haylen::lua::Stack::read<float>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "step", [&] { result.step = haylen::lua::Stack::read<float>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "lengthScale", [&] { result.lengthScale = haylen::lua::Stack::read<float>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "angleVariation", [&] { result.angleVariation = haylen::lua::Stack::read<float>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "stepVariation", [&] { result.stepVariation = haylen::lua::Stack::read<float>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "bend", [&] { result.bend = haylen::lua::Stack::read<float>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "thickness", [&] { result.thickness = readProcedural3dGenerators3DThickness(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "seed", [&] { result.seed = haylen::lua::Stack::read<std::uint64_t>(L, -1); });
        return result;
    }

    [[nodiscard]] static haylen::procedural3d::Generators3DClient::PlantRule readProcedural3dGenerators3DPlantRule(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::procedural3d::Generators3DClient::PlantRule result;
        haylen::lua::ContractValues::readField(L, table, "symbol", [&] { result.symbol = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, -1)); });
        haylen::lua::ContractValues::readField(L, table, "text", [&] { result.text = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, -1)); });
        haylen::lua::ContractValues::readField(L, table, "weight", [&] { result.weight = haylen::lua::Stack::read<float>(L, -1); });
        return result;
    }

    [[nodiscard]] static std::span<const HaylenProcedural3DGenerators3DPlantRule> readProcedural3dGenerators3DPlantRuleList(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        const auto count = static_cast<std::size_t>(luaL_len(L, table));
        const std::span<HaylenProcedural3DGenerators3DPlantRule> items = storage.makeItems<HaylenProcedural3DGenerators3DPlantRule>(count);
        const std::span<haylen::procedural3d::Generators3DClient::PlantRule> values = storage.makeItems<haylen::procedural3d::Generators3DClient::PlantRule>(count);
        for (std::size_t position = 0; position < count; ++position) {
            haylen::lua::ContractValues::readItem(L, table, position + 1, [&] { values[position] = readProcedural3dGenerators3DPlantRule(L, -1, storage); });
            items[position] = haylen::procedural3d::Generators3DClient::PlantRule::toC(values[position]);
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

    [[nodiscard]] static haylen::procedural3d::Generators3DClient::Relief readProcedural3dGenerators3DRelief(lua_State* L, int index) {
        haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::procedural3d::Generators3DClient::Relief result;
        haylen::lua::ContractValues::readField(L, table, "amplitude", [&] { result.amplitude = haylen::lua::Stack::read<float>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "noise", [&] { result.noise = readProcedural3dGenerators3DNoise(L, -1); });
        return result;
    }

    [[nodiscard]] static haylen::procedural3d::Generators3DClient::Roof readProcedural3dGenerators3DRoof(lua_State* L, int index) {
        haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::procedural3d::Generators3DClient::Roof result;
        haylen::lua::ContractValues::readField(L, table, "shape", [&] { result.shape = haylen::lua::Stack::read<haylen::procedural3d::Generators3DClient::RoofShape>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "parapetHeight", [&] { result.parapetHeight = haylen::lua::Stack::read<float>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "parapetWidth", [&] { result.parapetWidth = haylen::lua::Stack::read<float>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "pitch", [&] { result.pitch = haylen::lua::Stack::read<float>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "overhang", [&] { result.overhang = haylen::lua::Stack::read<float>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "thickness", [&] { result.thickness = haylen::lua::Stack::read<float>(L, -1); });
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

    [[nodiscard]] static haylen::procedural3d::Generators3DClient::SurfaceOptions readProcedural3dGenerators3DSurfaceOptions(lua_State* L, int index) {
        haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::procedural3d::Generators3DClient::SurfaceOptions result;
        haylen::lua::ContractValues::readField(L, table, "method", [&] { result.method = haylen::lua::Stack::read<haylen::procedural3d::Generators3DClient::SurfaceMethod>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "level", [&] { result.level = haylen::lua::Stack::read<float>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "limited", [&] { result.limited = haylen::lua::Stack::read<bool>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "region", [&] { result.region = haylen::lua::Stack::read<haylen::math::Box3D>(L, -1); });
        return result;
    }

    [[nodiscard]] static haylen::procedural3d::Generators3DClient::Thickness readProcedural3dGenerators3DThickness(lua_State* L, int index) {
        haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::procedural3d::Generators3DClient::Thickness result;
        haylen::lua::ContractValues::readField(L, table, "tipRadius", [&] { result.tipRadius = haylen::lua::Stack::read<float>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "exponent", [&] { result.exponent = haylen::lua::Stack::read<float>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "taper", [&] { result.taper = haylen::lua::Stack::read<float>(L, -1); });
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

    [[nodiscard]] static haylen::procedural3d::Generators3DClient::TreeMeshOptions readProcedural3dGenerators3DTreeMeshOptions(lua_State* L, int index) {
        haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::procedural3d::Generators3DClient::TreeMeshOptions result;
        haylen::lua::ContractValues::readField(L, table, "sides", [&] { result.sides = haylen::lua::Stack::read<std::int32_t>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "minRadius", [&] { result.minRadius = haylen::lua::Stack::read<float>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "barkLength", [&] { result.barkLength = haylen::lua::Stack::read<float>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "leaves", [&] { result.leaves = readProcedural3dGenerators3DLeaves(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "seed", [&] { result.seed = haylen::lua::Stack::read<std::uint64_t>(L, -1); });
        return result;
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

    [[nodiscard]] static haylen::procedural3d::Generators3DClient::Windows readProcedural3dGenerators3DWindows(lua_State* L, int index) {
        haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::procedural3d::Generators3DClient::Windows result;
        haylen::lua::ContractValues::readField(L, table, "size", [&] { result.size = haylen::lua::Stack::read<haylen::math::Vec2>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "sill", [&] { result.sill = haylen::lua::Stack::read<float>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "spacing", [&] { result.spacing = haylen::lua::Stack::read<float>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "margin", [&] { result.margin = haylen::lua::Stack::read<float>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "depth", [&] { result.depth = haylen::lua::Stack::read<float>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "groundFloor", [&] { result.groundFloor = haylen::lua::Stack::read<bool>(L, -1); });
        return result;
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
