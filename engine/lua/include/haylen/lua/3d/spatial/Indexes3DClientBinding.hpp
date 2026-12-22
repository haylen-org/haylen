// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `82ab39e9d612696bd1fdcd09c4099116a6f4b72c7a91c96848d8b1968dc3d6ef`.
#pragma once

#include <array>
#include <cstddef>
#include <lua.hpp>
#include <span>

#include "haylen/3d/spatial/Indexes3DClient.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/TypeConverter.hpp"

namespace haylen::lua::spatial3d {

// The client of the service `haylen.spatial3d.Indexes3D` for scripts, a userdata whose methods call the functions of the object that the C++ layer handed over. The spatial indexes of plugins, each one kept until it is released or its owner ends. The queries fill sinks from lists that each index keeps between calls, so queries that repeat allocate nothing.
class Indexes3DClientBinding final {
  public:
    static constexpr const char* kMetatable = "haylen.spatial3d.Indexes3D";

    // The methods of the client, which `lua::ContractClients::install` puts in its metatable.
    [[nodiscard]] static const luaL_Reg* getMethods() noexcept {
        static constexpr std::array<luaL_Reg, 16> methods{{
            {"create", &create},
            {"release", &release},
            {"set", &set},
            {"setAll", &setAll},
            {"setSphere", &setSphere},
            {"removeEntry", &removeEntry},
            {"clear", &clear},
            {"build", &build},
            {"getCount", &getCount},
            {"query", &query},
            {"querySphere", &querySphere},
            {"queryPoint", &queryPoint},
            {"queryFrustum", &queryFrustum},
            {"raycast", &raycast},
            {"nearest", &nearest},
            {nullptr, nullptr},
        }};
        return methods.data();
    }

  private:
    static int create(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::spatial3d::Indexes3DClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto owner = haylen::lua::ContractValues::readOwner(L, 2);
            const auto options = readSpatial3dIndexes3DOptions(L, 3);
            const auto result = client.create(owner, options);
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    static int release(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::spatial3d::Indexes3DClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto index = haylen::lua::Stack::read<HaylenHandle>(L, 2);
            client.release(index);
            return 0;
        });
        // clang-format on
    }

    static int set(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::spatial3d::Indexes3DClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto index = haylen::lua::Stack::read<HaylenHandle>(L, 2);
            const auto id = haylen::lua::Stack::read<std::uint64_t>(L, 3);
            const auto bounds = haylen::lua::Stack::read<haylen::math::Box3D>(L, 4);
            client.set(index, id, bounds);
            return 0;
        });
        // clang-format on
    }

    static int setAll(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::spatial3d::Indexes3DClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto index = haylen::lua::Stack::read<HaylenHandle>(L, 2);
            const auto ids = readU64List(L, 3, storage);
            const auto bounds = readBox3dList(L, 4, storage);
            client.setAll(index, ids, bounds);
            return 0;
        });
        // clang-format on
    }

    static int setSphere(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::spatial3d::Indexes3DClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto index = haylen::lua::Stack::read<HaylenHandle>(L, 2);
            const auto id = haylen::lua::Stack::read<std::uint64_t>(L, 3);
            const auto center = haylen::lua::Stack::read<haylen::math::Vec3>(L, 4);
            const auto radius = haylen::lua::Stack::read<float>(L, 5);
            client.setSphere(index, id, center, radius);
            return 0;
        });
        // clang-format on
    }

    static int removeEntry(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::spatial3d::Indexes3DClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto index = haylen::lua::Stack::read<HaylenHandle>(L, 2);
            const auto id = haylen::lua::Stack::read<std::uint64_t>(L, 3);
            const auto result = client.removeEntry(index, id);
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    static int clear(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::spatial3d::Indexes3DClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto index = haylen::lua::Stack::read<HaylenHandle>(L, 2);
            client.clear(index);
            return 0;
        });
        // clang-format on
    }

    static int build(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::spatial3d::Indexes3DClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto index = haylen::lua::Stack::read<HaylenHandle>(L, 2);
            client.build(index);
            return 0;
        });
        // clang-format on
    }

    static int getCount(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::spatial3d::Indexes3DClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto index = haylen::lua::Stack::read<HaylenHandle>(L, 2);
            const auto result = client.getCount(index);
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    static int query(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::spatial3d::Indexes3DClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto index = haylen::lua::Stack::read<HaylenHandle>(L, 2);
            const auto area = haylen::lua::Stack::read<haylen::math::Box3D>(L, 3);
            const auto entries = haylen::lua::ContractValues::readSink(L, 4, &pushCSpatial3dIndexes3DEntry, storage);
            client.query(index, area, entries);
            return 0;
        });
        // clang-format on
    }

    static int querySphere(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::spatial3d::Indexes3DClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto index = haylen::lua::Stack::read<HaylenHandle>(L, 2);
            const auto center = haylen::lua::Stack::read<haylen::math::Vec3>(L, 3);
            const auto radius = haylen::lua::Stack::read<float>(L, 4);
            const auto entries = haylen::lua::ContractValues::readSink(L, 5, &pushCSpatial3dIndexes3DEntry, storage);
            client.querySphere(index, center, radius, entries);
            return 0;
        });
        // clang-format on
    }

    static int queryPoint(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::spatial3d::Indexes3DClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto index = haylen::lua::Stack::read<HaylenHandle>(L, 2);
            const auto point = haylen::lua::Stack::read<haylen::math::Vec3>(L, 3);
            const auto entries = haylen::lua::ContractValues::readSink(L, 4, &pushCSpatial3dIndexes3DEntry, storage);
            client.queryPoint(index, point, entries);
            return 0;
        });
        // clang-format on
    }

    static int queryFrustum(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::spatial3d::Indexes3DClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto index = haylen::lua::Stack::read<HaylenHandle>(L, 2);
            const auto viewProjection = haylen::lua::Stack::read<haylen::math::Mat4>(L, 3);
            const auto depthRange = haylen::lua::Stack::read<haylen::spatial3d::Indexes3DClient::DepthRange>(L, 4);
            const auto entries = haylen::lua::ContractValues::readSink(L, 5, &pushCSpatial3dIndexes3DEntry, storage);
            client.queryFrustum(index, viewProjection, depthRange, entries);
            return 0;
        });
        // clang-format on
    }

    static int raycast(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::spatial3d::Indexes3DClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto index = haylen::lua::Stack::read<HaylenHandle>(L, 2);
            const auto from = haylen::lua::Stack::read<haylen::math::Vec3>(L, 3);
            const auto to = haylen::lua::Stack::read<haylen::math::Vec3>(L, 4);
            const auto limit = haylen::lua::Stack::read<std::uint32_t>(L, 5);
            const auto hits = haylen::lua::ContractValues::readSink(L, 6, &pushCSpatial3dIndexes3DHit, storage);
            client.raycast(index, from, to, limit, hits);
            return 0;
        });
        // clang-format on
    }

    static int nearest(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::spatial3d::Indexes3DClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto index = haylen::lua::Stack::read<HaylenHandle>(L, 2);
            const auto point = haylen::lua::Stack::read<haylen::math::Vec3>(L, 3);
            const auto count = haylen::lua::Stack::read<std::uint32_t>(L, 4);
            const auto maxDistance = haylen::lua::Stack::read<float>(L, 5);
            const auto neighbors = haylen::lua::ContractValues::readSink(L, 6, &pushCSpatial3dIndexes3DNeighbor, storage);
            client.nearest(index, point, count, maxDistance, neighbors);
            return 0;
        });
        // clang-format on
    }

    static void pushCSpatial3dIndexes3DEntry(lua_State* L, const void* value) {
        pushSpatial3dIndexes3DEntry(L, haylen::spatial3d::Indexes3DClient::Entry::fromC(*static_cast<const HaylenSpatial3DIndexes3DEntry*>(value)));
    }

    static void pushCSpatial3dIndexes3DHit(lua_State* L, const void* value) {
        pushSpatial3dIndexes3DHit(L, haylen::spatial3d::Indexes3DClient::Hit::fromC(*static_cast<const HaylenSpatial3DIndexes3DHit*>(value)));
    }

    static void pushCSpatial3dIndexes3DNeighbor(lua_State* L, const void* value) {
        pushSpatial3dIndexes3DNeighbor(L, haylen::spatial3d::Indexes3DClient::Neighbor::fromC(*static_cast<const HaylenSpatial3DIndexes3DNeighbor*>(value)));
    }

    static void pushSpatial3dIndexes3DEntry(lua_State* L, const haylen::spatial3d::Indexes3DClient::Entry& value) {
        lua_createtable(L, 0, 1);
        haylen::lua::Stack::push(L, value.id);
        lua_setfield(L, -2, "id");
    }

    static void pushSpatial3dIndexes3DHit(lua_State* L, const haylen::spatial3d::Indexes3DClient::Hit& value) {
        lua_createtable(L, 0, 4);
        haylen::lua::Stack::push(L, value.id);
        lua_setfield(L, -2, "id");
        haylen::lua::Stack::push(L, value.point);
        lua_setfield(L, -2, "point");
        haylen::lua::Stack::push(L, value.normal);
        lua_setfield(L, -2, "normal");
        haylen::lua::Stack::push(L, value.distance);
        lua_setfield(L, -2, "distance");
    }

    static void pushSpatial3dIndexes3DNeighbor(lua_State* L, const haylen::spatial3d::Indexes3DClient::Neighbor& value) {
        lua_createtable(L, 0, 2);
        haylen::lua::Stack::push(L, value.id);
        lua_setfield(L, -2, "id");
        haylen::lua::Stack::push(L, value.distance);
        lua_setfield(L, -2, "distance");
    }

    [[nodiscard]] static std::span<const HaylenBox3D> readBox3dList(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        luaL_checktype(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        const auto count = static_cast<std::size_t>(luaL_len(L, table));
        const std::span<HaylenBox3D> items = storage.makeItems<HaylenBox3D>(count);
        for (std::size_t position = 0; position < count; ++position) {
            lua_rawgeti(L, table, static_cast<lua_Integer>(position + 1));
            items[position] = haylen::core::ContractValues::toC(haylen::lua::Stack::read<haylen::math::Box3D>(L, -1));
            lua_pop(L, 1);
        }
        return items;
    }

    [[nodiscard]] static haylen::spatial3d::Indexes3DClient::Options readSpatial3dIndexes3DOptions(lua_State* L, int index) {
        luaL_checktype(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::spatial3d::Indexes3DClient::Options result;
        lua_getfield(L, table, "structure");
        if (!lua_isnil(L, -1)) {
            result.structure = haylen::lua::Stack::read<haylen::spatial3d::Indexes3DClient::Structure>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "margin");
        if (!lua_isnil(L, -1)) {
            result.margin = haylen::lua::Stack::read<float>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "cellSize");
        if (!lua_isnil(L, -1)) {
            result.cellSize = haylen::lua::Stack::read<float>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "region");
        if (!lua_isnil(L, -1)) {
            result.region = haylen::lua::Stack::read<haylen::math::Box3D>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "maxEntries");
        if (!lua_isnil(L, -1)) {
            result.maxEntries = haylen::lua::Stack::read<std::uint32_t>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "maxDepth");
        if (!lua_isnil(L, -1)) {
            result.maxDepth = haylen::lua::Stack::read<std::uint32_t>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "looseness");
        if (!lua_isnil(L, -1)) {
            result.looseness = haylen::lua::Stack::read<float>(L, -1);
        }
        lua_pop(L, 1);
        return result;
    }

    [[nodiscard]] static std::span<const uint64_t> readU64List(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        luaL_checktype(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        const auto count = static_cast<std::size_t>(luaL_len(L, table));
        const std::span<uint64_t> items = storage.makeItems<uint64_t>(count);
        for (std::size_t position = 0; position < count; ++position) {
            lua_rawgeti(L, table, static_cast<lua_Integer>(position + 1));
            items[position] = haylen::lua::Stack::read<std::uint64_t>(L, -1);
            lua_pop(L, 1);
        }
        return items;
    }
};

} // namespace haylen::lua::spatial3d
