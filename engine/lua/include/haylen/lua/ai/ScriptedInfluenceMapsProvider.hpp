// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `1f83395c7d6d3450600790fb8d3eb05cbb95b59b9d54b4b8e365cdccdfae8b28`.
#pragma once

#include <lua.hpp>
#include <string>
#include <string_view>

#include "haylen/ai/Falloff.hpp"
#include "haylen/ai/InfluenceMapsClient.hpp"
#include "haylen/ai/InfluenceMapsProvider.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/ScriptedProvider.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/TypeConverter.hpp"

namespace haylen::lua::ai {

// The provider of the service `haylen.ai.InfluenceMaps` that a Lua table gives, calling the method of the table with the name of each function. The influence maps of plugins, grids of influence over the world, such as the threat of enemies or the pull of resources, each kept until it is released or its owner ends. The cell of the column `c` and the row `r` covers the square from `origin + (c, r) * cellSize`.
class ScriptedInfluenceMapsProvider final : public haylen::ai::InfluenceMapsProvider, public haylen::lua::ScriptedProvider {
  public:
    ScriptedInfluenceMapsProvider() noexcept : ScriptedProvider(kName) {}

    static constexpr std::string_view kName = "haylen.ai.InfluenceMaps";

    [[nodiscard]] HaylenObject getProvidedObject() noexcept override {
        return getObject();
    }

    [[nodiscard]] HaylenObject* findProvidedInner() noexcept override {
        return &getInnerObject();
    }

    [[nodiscard]] std::string findMissing(lua_State* L, int index) const override {
        return nameMissing(L, index, {"create", "release", "getCell", "setCell", "sample", "stamp", "propagate", "scale", "addMap", "fill", "findHighest", "findLowest"});
    }

    [[nodiscard]] HaylenHandle create(HaylenOwner owner, const haylen::ai::InfluenceMapsClient::Options& options) override {
        HaylenHandle result{};
        // clang-format off
        runMethod("create", [&](lua_State* L) {
            haylen::lua::ContractValues::pushOwner(L, owner);
            pushAiInfluenceMapsOptions(L, options);
            callMethod(L, 2, 1);
            result = haylen::lua::Stack::read<HaylenHandle>(L, -1);
        });
        // clang-format on
        return result;
    }

    void release(HaylenHandle map) override {
        // clang-format off
        runMethod("release", [&](lua_State* L) {
            haylen::lua::Stack::push(L, map);
            callMethod(L, 1, 0);
        });
        // clang-format on
    }

    [[nodiscard]] float getCell(HaylenHandle map, std::int32_t column, std::int32_t row) override {
        float result{};
        // clang-format off
        runMethod("getCell", [&](lua_State* L) {
            haylen::lua::Stack::push(L, map);
            haylen::lua::Stack::push(L, column);
            haylen::lua::Stack::push(L, row);
            callMethod(L, 3, 1);
            result = haylen::lua::Stack::read<float>(L, -1);
        });
        // clang-format on
        return result;
    }

    void setCell(HaylenHandle map, std::int32_t column, std::int32_t row, float value) override {
        // clang-format off
        runMethod("setCell", [&](lua_State* L) {
            haylen::lua::Stack::push(L, map);
            haylen::lua::Stack::push(L, column);
            haylen::lua::Stack::push(L, row);
            haylen::lua::Stack::push(L, value);
            callMethod(L, 4, 0);
        });
        // clang-format on
    }

    [[nodiscard]] float sample(HaylenHandle map, haylen::math::Vec2 position) override {
        float result{};
        // clang-format off
        runMethod("sample", [&](lua_State* L) {
            haylen::lua::Stack::push(L, map);
            haylen::lua::Stack::push(L, position);
            callMethod(L, 2, 1);
            result = haylen::lua::Stack::read<float>(L, -1);
        });
        // clang-format on
        return result;
    }

    void stamp(HaylenHandle map, haylen::math::Vec2 center, float strength, float radius, haylen::ai::Falloff falloff) override {
        // clang-format off
        runMethod("stamp", [&](lua_State* L) {
            haylen::lua::Stack::push(L, map);
            haylen::lua::Stack::push(L, center);
            haylen::lua::Stack::push(L, strength);
            haylen::lua::Stack::push(L, radius);
            haylen::lua::Stack::push(L, falloff);
            callMethod(L, 5, 0);
        });
        // clang-format on
    }

    void propagate(HaylenHandle map, float decay, float momentum) override {
        // clang-format off
        runMethod("propagate", [&](lua_State* L) {
            haylen::lua::Stack::push(L, map);
            haylen::lua::Stack::push(L, decay);
            haylen::lua::Stack::push(L, momentum);
            callMethod(L, 3, 0);
        });
        // clang-format on
    }

    void scale(HaylenHandle map, float factor) override {
        // clang-format off
        runMethod("scale", [&](lua_State* L) {
            haylen::lua::Stack::push(L, map);
            haylen::lua::Stack::push(L, factor);
            callMethod(L, 2, 0);
        });
        // clang-format on
    }

    void addMap(HaylenHandle map, HaylenHandle other, float weight) override {
        // clang-format off
        runMethod("addMap", [&](lua_State* L) {
            haylen::lua::Stack::push(L, map);
            haylen::lua::Stack::push(L, other);
            haylen::lua::Stack::push(L, weight);
            callMethod(L, 3, 0);
        });
        // clang-format on
    }

    void fill(HaylenHandle map, float value) override {
        // clang-format off
        runMethod("fill", [&](lua_State* L) {
            haylen::lua::Stack::push(L, map);
            haylen::lua::Stack::push(L, value);
            callMethod(L, 2, 0);
        });
        // clang-format on
    }

    [[nodiscard]] haylen::ai::InfluenceMapsClient::Spot findHighest(HaylenHandle map, haylen::math::Vec2 center, float radius) override {
        haylen::ai::InfluenceMapsClient::Spot result{};
        // clang-format off
        runMethod("findHighest", [&](lua_State* L) {
            haylen::lua::Stack::push(L, map);
            haylen::lua::Stack::push(L, center);
            haylen::lua::Stack::push(L, radius);
            callMethod(L, 3, 1);
            result = readAiInfluenceMapsSpot(L, -1);
        });
        // clang-format on
        return result;
    }

    [[nodiscard]] haylen::ai::InfluenceMapsClient::Spot findLowest(HaylenHandle map, haylen::math::Vec2 center, float radius) override {
        haylen::ai::InfluenceMapsClient::Spot result{};
        // clang-format off
        runMethod("findLowest", [&](lua_State* L) {
            haylen::lua::Stack::push(L, map);
            haylen::lua::Stack::push(L, center);
            haylen::lua::Stack::push(L, radius);
            callMethod(L, 3, 1);
            result = readAiInfluenceMapsSpot(L, -1);
        });
        // clang-format on
        return result;
    }

  private:
    static void pushAiInfluenceMapsOptions(lua_State* L, const haylen::ai::InfluenceMapsClient::Options& value) {
        lua_createtable(L, 0, 4);
        haylen::lua::Stack::push(L, value.columns);
        lua_setfield(L, -2, "columns");
        haylen::lua::Stack::push(L, value.rows);
        lua_setfield(L, -2, "rows");
        haylen::lua::Stack::push(L, value.cellSize);
        lua_setfield(L, -2, "cellSize");
        haylen::lua::Stack::push(L, value.origin);
        lua_setfield(L, -2, "origin");
    }

    [[nodiscard]] static haylen::ai::InfluenceMapsClient::Spot readAiInfluenceMapsSpot(lua_State* L, int index) {
        haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::ai::InfluenceMapsClient::Spot result;
        haylen::lua::ContractValues::readField(L, table, "found", [&] { result.found = haylen::lua::Stack::read<bool>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "position", [&] { result.position = haylen::lua::Stack::read<haylen::math::Vec2>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "value", [&] { result.value = haylen::lua::Stack::read<float>(L, -1); });
        return result;
    }
};

} // namespace haylen::lua::ai
