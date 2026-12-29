// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `98f15019ed0aae2e9d1e26bfc9c7c6414de6c9ed76b97098700d6de01bfc160e`.
#pragma once

#include <cstddef>
#include <lua.hpp>
#include <span>
#include <string>
#include <string_view>

#include "haylen/3d/spatial/Indexes3DClient.hpp"
#include "haylen/3d/spatial/Indexes3DProvider.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/ScriptedProvider.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/TypeConverter.hpp"

namespace haylen::lua::spatial3d {

// The provider of the service `haylen.spatial3d.Indexes3D` that a Lua table gives, calling the method of the table with the name of each function. The spatial indexes of plugins, each one kept until it is released or its owner ends. The queries fill sinks from lists that each index keeps between calls, so queries that repeat allocate nothing.
class ScriptedIndexes3DProvider final : public haylen::spatial3d::Indexes3DProvider, public haylen::lua::ScriptedProvider {
  public:
    ScriptedIndexes3DProvider() noexcept : ScriptedProvider(kName) {}

    static constexpr std::string_view kName = "haylen.spatial3d.Indexes3D";

    [[nodiscard]] HaylenObject getProvidedObject() noexcept override {
        return getObject();
    }

    [[nodiscard]] HaylenObject* findProvidedInner() noexcept override {
        return &getInnerObject();
    }

    [[nodiscard]] std::string findMissing(lua_State* L, int index) const override {
        return nameMissing(L, index, {"create", "release", "set", "setAll", "setSphere", "removeEntry", "clear", "build", "getCount", "query", "querySphere", "queryPoint", "queryFrustum", "raycast", "nearest"});
    }

    [[nodiscard]] HaylenHandle create(HaylenOwner owner, const haylen::spatial3d::Indexes3DClient::Options& options) override {
        HaylenHandle result{};
        // clang-format off
        runMethod("create", [&](lua_State* L) {
            haylen::lua::ContractValues::pushOwner(L, owner);
            pushSpatial3dIndexes3DOptions(L, options);
            callMethod(L, 2, 1);
            result = haylen::lua::Stack::read<HaylenHandle>(L, -1);
        });
        // clang-format on
        return result;
    }

    void release(HaylenHandle index) override {
        // clang-format off
        runMethod("release", [&](lua_State* L) {
            haylen::lua::Stack::push(L, index);
            callMethod(L, 1, 0);
        });
        // clang-format on
    }

    void set(HaylenHandle index, std::uint64_t id, haylen::math::Box3D bounds) override {
        // clang-format off
        runMethod("set", [&](lua_State* L) {
            haylen::lua::Stack::push(L, index);
            haylen::lua::Stack::push(L, id);
            haylen::lua::Stack::push(L, bounds);
            callMethod(L, 3, 0);
        });
        // clang-format on
    }

    void setAll(HaylenHandle index, std::span<const uint64_t> ids, std::span<const HaylenBox3D> bounds) override {
        // clang-format off
        runMethod("setAll", [&](lua_State* L) {
            haylen::lua::Stack::push(L, index);
            pushU64List(L, ids);
            pushBox3dList(L, bounds);
            callMethod(L, 3, 0);
        });
        // clang-format on
    }

    void setSphere(HaylenHandle index, std::uint64_t id, haylen::math::Vec3 center, float radius) override {
        // clang-format off
        runMethod("setSphere", [&](lua_State* L) {
            haylen::lua::Stack::push(L, index);
            haylen::lua::Stack::push(L, id);
            haylen::lua::Stack::push(L, center);
            haylen::lua::Stack::push(L, radius);
            callMethod(L, 4, 0);
        });
        // clang-format on
    }

    [[nodiscard]] bool removeEntry(HaylenHandle index, std::uint64_t id) override {
        bool result{};
        // clang-format off
        runMethod("removeEntry", [&](lua_State* L) {
            haylen::lua::Stack::push(L, index);
            haylen::lua::Stack::push(L, id);
            callMethod(L, 2, 1);
            result = haylen::lua::Stack::read<bool>(L, -1);
        });
        // clang-format on
        return result;
    }

    void clear(HaylenHandle index) override {
        // clang-format off
        runMethod("clear", [&](lua_State* L) {
            haylen::lua::Stack::push(L, index);
            callMethod(L, 1, 0);
        });
        // clang-format on
    }

    void build(HaylenHandle index) override {
        // clang-format off
        runMethod("build", [&](lua_State* L) {
            haylen::lua::Stack::push(L, index);
            callMethod(L, 1, 0);
        });
        // clang-format on
    }

    [[nodiscard]] std::uint64_t getCount(HaylenHandle index) override {
        std::uint64_t result{};
        // clang-format off
        runMethod("getCount", [&](lua_State* L) {
            haylen::lua::Stack::push(L, index);
            callMethod(L, 1, 1);
            result = haylen::lua::Stack::read<std::uint64_t>(L, -1);
        });
        // clang-format on
        return result;
    }

    void query(HaylenHandle index, haylen::math::Box3D area, HaylenSink entries) override {
        haylen::lua::ContractValues::Lent lent;
        // clang-format off
        runMethod("query", [&](lua_State* L) {
            haylen::lua::Stack::push(L, index);
            haylen::lua::Stack::push(L, area);
            haylen::lua::ContractValues::pushSink(L, entries, &writeSpatial3dIndexes3DEntry, lent);
            callMethod(L, 3, 0);
        });
        // clang-format on
    }

    void querySphere(HaylenHandle index, haylen::math::Vec3 center, float radius, HaylenSink entries) override {
        haylen::lua::ContractValues::Lent lent;
        // clang-format off
        runMethod("querySphere", [&](lua_State* L) {
            haylen::lua::Stack::push(L, index);
            haylen::lua::Stack::push(L, center);
            haylen::lua::Stack::push(L, radius);
            haylen::lua::ContractValues::pushSink(L, entries, &writeSpatial3dIndexes3DEntry, lent);
            callMethod(L, 4, 0);
        });
        // clang-format on
    }

    void queryPoint(HaylenHandle index, haylen::math::Vec3 point, HaylenSink entries) override {
        haylen::lua::ContractValues::Lent lent;
        // clang-format off
        runMethod("queryPoint", [&](lua_State* L) {
            haylen::lua::Stack::push(L, index);
            haylen::lua::Stack::push(L, point);
            haylen::lua::ContractValues::pushSink(L, entries, &writeSpatial3dIndexes3DEntry, lent);
            callMethod(L, 3, 0);
        });
        // clang-format on
    }

    void queryFrustum(HaylenHandle index, const haylen::math::Mat4& viewProjection, haylen::spatial3d::Indexes3DClient::DepthRange depthRange, HaylenSink entries) override {
        haylen::lua::ContractValues::Lent lent;
        // clang-format off
        runMethod("queryFrustum", [&](lua_State* L) {
            haylen::lua::Stack::push(L, index);
            haylen::lua::Stack::push(L, viewProjection);
            haylen::lua::Stack::push(L, depthRange);
            haylen::lua::ContractValues::pushSink(L, entries, &writeSpatial3dIndexes3DEntry, lent);
            callMethod(L, 4, 0);
        });
        // clang-format on
    }

    void raycast(HaylenHandle index, haylen::math::Vec3 from, haylen::math::Vec3 to, std::uint32_t limit, HaylenSink hits) override {
        haylen::lua::ContractValues::Lent lent;
        // clang-format off
        runMethod("raycast", [&](lua_State* L) {
            haylen::lua::Stack::push(L, index);
            haylen::lua::Stack::push(L, from);
            haylen::lua::Stack::push(L, to);
            haylen::lua::Stack::push(L, limit);
            haylen::lua::ContractValues::pushSink(L, hits, &writeSpatial3dIndexes3DHit, lent);
            callMethod(L, 5, 0);
        });
        // clang-format on
    }

    void nearest(HaylenHandle index, haylen::math::Vec3 point, std::uint32_t count, float maxDistance, HaylenSink neighbors) override {
        haylen::lua::ContractValues::Lent lent;
        // clang-format off
        runMethod("nearest", [&](lua_State* L) {
            haylen::lua::Stack::push(L, index);
            haylen::lua::Stack::push(L, point);
            haylen::lua::Stack::push(L, count);
            haylen::lua::Stack::push(L, maxDistance);
            haylen::lua::ContractValues::pushSink(L, neighbors, &writeSpatial3dIndexes3DNeighbor, lent);
            callMethod(L, 5, 0);
        });
        // clang-format on
    }

  private:
    static void pushBox3dList(lua_State* L, std::span<const HaylenBox3D> items) {
        lua_createtable(L, static_cast<int>(items.size()), 0);
        for (std::size_t position = 0; position < items.size(); ++position) {
            haylen::lua::Stack::push(L, haylen::core::ContractValues::fromC(items[position]));
            lua_rawseti(L, -2, static_cast<lua_Integer>(position + 1));
        }
    }

    static void pushSpatial3dIndexes3DOptions(lua_State* L, const haylen::spatial3d::Indexes3DClient::Options& value) {
        lua_createtable(L, 0, 7);
        haylen::lua::Stack::push(L, value.structure);
        lua_setfield(L, -2, "structure");
        haylen::lua::Stack::push(L, value.margin);
        lua_setfield(L, -2, "margin");
        haylen::lua::Stack::push(L, value.cellSize);
        lua_setfield(L, -2, "cellSize");
        haylen::lua::Stack::push(L, value.bounds);
        lua_setfield(L, -2, "bounds");
        haylen::lua::Stack::push(L, value.maxEntries);
        lua_setfield(L, -2, "maxEntries");
        haylen::lua::Stack::push(L, value.maxDepth);
        lua_setfield(L, -2, "maxDepth");
        haylen::lua::Stack::push(L, value.looseness);
        lua_setfield(L, -2, "looseness");
    }

    static void pushU64List(lua_State* L, std::span<const uint64_t> items) {
        lua_createtable(L, static_cast<int>(items.size()), 0);
        for (std::size_t position = 0; position < items.size(); ++position) {
            haylen::lua::Stack::push(L, items[position]);
            lua_rawseti(L, -2, static_cast<lua_Integer>(position + 1));
        }
    }

    [[nodiscard]] static haylen::spatial3d::Indexes3DClient::Entry readSpatial3dIndexes3DEntry(lua_State* L, int index) {
        haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::spatial3d::Indexes3DClient::Entry result;
        haylen::lua::ContractValues::readField(L, table, "id", [&] { result.id = haylen::lua::Stack::read<std::uint64_t>(L, -1); });
        return result;
    }

    [[nodiscard]] static haylen::spatial3d::Indexes3DClient::Hit readSpatial3dIndexes3DHit(lua_State* L, int index) {
        haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::spatial3d::Indexes3DClient::Hit result;
        haylen::lua::ContractValues::readField(L, table, "id", [&] { result.id = haylen::lua::Stack::read<std::uint64_t>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "point", [&] { result.point = haylen::lua::Stack::read<haylen::math::Vec3>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "normal", [&] { result.normal = haylen::lua::Stack::read<haylen::math::Vec3>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "distance", [&] { result.distance = haylen::lua::Stack::read<float>(L, -1); });
        return result;
    }

    [[nodiscard]] static haylen::spatial3d::Indexes3DClient::Neighbor readSpatial3dIndexes3DNeighbor(lua_State* L, int index) {
        haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::spatial3d::Indexes3DClient::Neighbor result;
        haylen::lua::ContractValues::readField(L, table, "id", [&] { result.id = haylen::lua::Stack::read<std::uint64_t>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "distance", [&] { result.distance = haylen::lua::Stack::read<float>(L, -1); });
        return result;
    }

    static void writeSpatial3dIndexes3DEntry(lua_State* L, int index, const HaylenSink& sink) {
        const haylen::spatial3d::Indexes3DClient::Entry value = readSpatial3dIndexes3DEntry(L, index);
        const HaylenSpatial3DIndexes3DEntry converted = haylen::spatial3d::Indexes3DClient::Entry::toC(value);
        sink.write(sink.user, &converted);
    }

    static void writeSpatial3dIndexes3DHit(lua_State* L, int index, const HaylenSink& sink) {
        const haylen::spatial3d::Indexes3DClient::Hit value = readSpatial3dIndexes3DHit(L, index);
        const HaylenSpatial3DIndexes3DHit converted = haylen::spatial3d::Indexes3DClient::Hit::toC(value);
        sink.write(sink.user, &converted);
    }

    static void writeSpatial3dIndexes3DNeighbor(lua_State* L, int index, const HaylenSink& sink) {
        const haylen::spatial3d::Indexes3DClient::Neighbor value = readSpatial3dIndexes3DNeighbor(L, index);
        const HaylenSpatial3DIndexes3DNeighbor converted = haylen::spatial3d::Indexes3DClient::Neighbor::toC(value);
        sink.write(sink.user, &converted);
    }
};

} // namespace haylen::lua::spatial3d
