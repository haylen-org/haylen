// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `7f8e88e9cac327b43cdb2041a3fd1e99a2e04349f94f26528527cb6b18d5259f`.
#pragma once

#include <array>
#include <cstddef>
#include <lua.hpp>
#include <span>

#include "haylen/2d/spatial/Indexes2DClient.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/TypeConverter.hpp"

namespace haylen::lua::spatial2d {

// The client of the service `haylen.spatial2d.Indexes2D` for scripts, a userdata whose methods call the functions of the object that the C++ layer handed over. The spatial indexes of plugins, each one kept until it is released or its owner ends. The queries fill sinks from lists that each index keeps between calls, so queries that repeat allocate nothing.
class Indexes2DClientBinding final {
  public:
    static constexpr const char* kMetatable = "haylen.spatial2d.Indexes2D";

    // The methods of the client, which `lua::ContractClients::install` puts in its metatable.
    [[nodiscard]] static const luaL_Reg* getMethods() noexcept {
        static constexpr std::array<luaL_Reg, 15> methods{{
            {"create", &create},
            {"release", &release},
            {"set", &set},
            {"setAll", &setAll},
            {"setCircle", &setCircle},
            {"removeEntry", &removeEntry},
            {"clear", &clear},
            {"build", &build},
            {"getCount", &getCount},
            {"query", &query},
            {"queryCircle", &queryCircle},
            {"queryPoint", &queryPoint},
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
            const haylen::spatial2d::Indexes2DClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto owner = haylen::lua::ContractValues::readOwner(L, 2);
            const auto options = readSpatial2dIndexes2DOptions(L, 3);
            const auto result = client.create(owner, options);
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    static int release(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::spatial2d::Indexes2DClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto index = haylen::lua::Stack::read<HaylenHandle>(L, 2);
            client.release(index);
            return 0;
        });
        // clang-format on
    }

    static int set(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::spatial2d::Indexes2DClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto index = haylen::lua::Stack::read<HaylenHandle>(L, 2);
            const auto id = haylen::lua::Stack::read<std::uint64_t>(L, 3);
            const auto bounds = haylen::lua::Stack::read<haylen::math::Rect2D>(L, 4);
            client.set(index, id, bounds);
            return 0;
        });
        // clang-format on
    }

    static int setAll(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::spatial2d::Indexes2DClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto index = haylen::lua::Stack::read<HaylenHandle>(L, 2);
            const auto ids = readU64List(L, 3, storage);
            const auto bounds = readRectList(L, 4, storage);
            client.setAll(index, ids, bounds);
            return 0;
        });
        // clang-format on
    }

    static int setCircle(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::spatial2d::Indexes2DClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto index = haylen::lua::Stack::read<HaylenHandle>(L, 2);
            const auto id = haylen::lua::Stack::read<std::uint64_t>(L, 3);
            const auto center = haylen::lua::Stack::read<haylen::math::Vec2>(L, 4);
            const auto radius = haylen::lua::Stack::read<float>(L, 5);
            client.setCircle(index, id, center, radius);
            return 0;
        });
        // clang-format on
    }

    static int removeEntry(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::spatial2d::Indexes2DClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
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
            const haylen::spatial2d::Indexes2DClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto index = haylen::lua::Stack::read<HaylenHandle>(L, 2);
            client.clear(index);
            return 0;
        });
        // clang-format on
    }

    static int build(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::spatial2d::Indexes2DClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto index = haylen::lua::Stack::read<HaylenHandle>(L, 2);
            client.build(index);
            return 0;
        });
        // clang-format on
    }

    static int getCount(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::spatial2d::Indexes2DClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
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
            const haylen::spatial2d::Indexes2DClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto index = haylen::lua::Stack::read<HaylenHandle>(L, 2);
            const auto area = haylen::lua::Stack::read<haylen::math::Rect2D>(L, 3);
            const auto entries = haylen::lua::ContractValues::readSink(L, 4, &pushCSpatial2dIndexes2DEntry, storage);
            client.query(index, area, entries);
            return 0;
        });
        // clang-format on
    }

    static int queryCircle(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::spatial2d::Indexes2DClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto index = haylen::lua::Stack::read<HaylenHandle>(L, 2);
            const auto center = haylen::lua::Stack::read<haylen::math::Vec2>(L, 3);
            const auto radius = haylen::lua::Stack::read<float>(L, 4);
            const auto entries = haylen::lua::ContractValues::readSink(L, 5, &pushCSpatial2dIndexes2DEntry, storage);
            client.queryCircle(index, center, radius, entries);
            return 0;
        });
        // clang-format on
    }

    static int queryPoint(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::spatial2d::Indexes2DClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto index = haylen::lua::Stack::read<HaylenHandle>(L, 2);
            const auto point = haylen::lua::Stack::read<haylen::math::Vec2>(L, 3);
            const auto entries = haylen::lua::ContractValues::readSink(L, 4, &pushCSpatial2dIndexes2DEntry, storage);
            client.queryPoint(index, point, entries);
            return 0;
        });
        // clang-format on
    }

    static int raycast(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::spatial2d::Indexes2DClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto index = haylen::lua::Stack::read<HaylenHandle>(L, 2);
            const auto from = haylen::lua::Stack::read<haylen::math::Vec2>(L, 3);
            const auto to = haylen::lua::Stack::read<haylen::math::Vec2>(L, 4);
            const auto limit = haylen::lua::Stack::read<std::uint32_t>(L, 5);
            const auto hits = haylen::lua::ContractValues::readSink(L, 6, &pushCSpatial2dIndexes2DHit, storage);
            client.raycast(index, from, to, limit, hits);
            return 0;
        });
        // clang-format on
    }

    static int nearest(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::spatial2d::Indexes2DClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto index = haylen::lua::Stack::read<HaylenHandle>(L, 2);
            const auto point = haylen::lua::Stack::read<haylen::math::Vec2>(L, 3);
            const auto count = haylen::lua::Stack::read<std::uint32_t>(L, 4);
            const auto maxDistance = haylen::lua::Stack::read<float>(L, 5);
            const auto neighbors = haylen::lua::ContractValues::readSink(L, 6, &pushCSpatial2dIndexes2DNeighbor, storage);
            client.nearest(index, point, count, maxDistance, neighbors);
            return 0;
        });
        // clang-format on
    }

    static void pushCSpatial2dIndexes2DEntry(lua_State* L, const void* value) {
        pushSpatial2dIndexes2DEntry(L, haylen::spatial2d::Indexes2DClient::Entry::fromC(*static_cast<const HaylenSpatial2DIndexes2DEntry*>(value)));
    }

    static void pushCSpatial2dIndexes2DHit(lua_State* L, const void* value) {
        pushSpatial2dIndexes2DHit(L, haylen::spatial2d::Indexes2DClient::Hit::fromC(*static_cast<const HaylenSpatial2DIndexes2DHit*>(value)));
    }

    static void pushCSpatial2dIndexes2DNeighbor(lua_State* L, const void* value) {
        pushSpatial2dIndexes2DNeighbor(L, haylen::spatial2d::Indexes2DClient::Neighbor::fromC(*static_cast<const HaylenSpatial2DIndexes2DNeighbor*>(value)));
    }

    static void pushSpatial2dIndexes2DEntry(lua_State* L, const haylen::spatial2d::Indexes2DClient::Entry& value) {
        lua_createtable(L, 0, 1);
        haylen::lua::Stack::push(L, value.id);
        lua_setfield(L, -2, "id");
    }

    static void pushSpatial2dIndexes2DHit(lua_State* L, const haylen::spatial2d::Indexes2DClient::Hit& value) {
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

    static void pushSpatial2dIndexes2DNeighbor(lua_State* L, const haylen::spatial2d::Indexes2DClient::Neighbor& value) {
        lua_createtable(L, 0, 2);
        haylen::lua::Stack::push(L, value.id);
        lua_setfield(L, -2, "id");
        haylen::lua::Stack::push(L, value.distance);
        lua_setfield(L, -2, "distance");
    }

    [[nodiscard]] static std::span<const HaylenRect> readRectList(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        luaL_checktype(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        const auto count = static_cast<std::size_t>(luaL_len(L, table));
        const std::span<HaylenRect> items = storage.makeItems<HaylenRect>(count);
        for (std::size_t position = 0; position < count; ++position) {
            lua_rawgeti(L, table, static_cast<lua_Integer>(position + 1));
            items[position] = haylen::core::ContractValues::toC(haylen::lua::Stack::read<haylen::math::Rect2D>(L, -1));
            lua_pop(L, 1);
        }
        return items;
    }

    [[nodiscard]] static haylen::spatial2d::Indexes2DClient::Options readSpatial2dIndexes2DOptions(lua_State* L, int index) {
        luaL_checktype(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::spatial2d::Indexes2DClient::Options result;
        lua_getfield(L, table, "structure");
        if (!lua_isnil(L, -1)) {
            result.structure = haylen::lua::Stack::read<haylen::spatial2d::Indexes2DClient::Structure>(L, -1);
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
        lua_getfield(L, table, "area");
        if (!lua_isnil(L, -1)) {
            result.area = haylen::lua::Stack::read<haylen::math::Rect2D>(L, -1);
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

} // namespace haylen::lua::spatial2d
