// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `62b5fde0acbad6363fc668a853a90769027cd381eaf56b9cf336d0cbfb4663ec`.
#pragma once

#include <array>
#include <lua.hpp>

#include "haylen/ai/Falloff.hpp"
#include "haylen/ai/InfluenceMapsClient.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/TypeConverter.hpp"

namespace haylen::lua::ai {

// The client of the service `haylen.ai.InfluenceMaps` for scripts, a userdata whose methods call the functions of the object that the C++ layer handed over. The influence maps of plugins, grids of influence over the world, such as the threat of enemies or the pull of resources, each kept until it is released or its owner ends. The cell of the column `c` and the row `r` covers the square from `origin + (c, r) * cellSize`.
class InfluenceMapsClientBinding final {
  public:
    static constexpr const char* kMetatable = "haylen.ai.InfluenceMaps";

    // The methods of the client, which `lua::ContractClients::install` puts in its metatable.
    [[nodiscard]] static const luaL_Reg* getMethods() noexcept {
        static constexpr std::array<luaL_Reg, 13> methods{{
            {"create", &create},
            {"release", &release},
            {"getCell", &getCell},
            {"setCell", &setCell},
            {"sample", &sample},
            {"stamp", &stamp},
            {"propagate", &propagate},
            {"scale", &scale},
            {"addMap", &addMap},
            {"fill", &fill},
            {"findHighest", &findHighest},
            {"findLowest", &findLowest},
            {nullptr, nullptr},
        }};
        return methods.data();
    }

  private:
    static int create(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::ai::InfluenceMapsClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto owner = haylen::lua::ContractValues::readOwner(L, 2);
            const auto options = readAiInfluenceMapsOptions(L, 3);
            const auto result = client.create(owner, options);
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    static int release(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::ai::InfluenceMapsClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto map = haylen::lua::Stack::read<HaylenHandle>(L, 2);
            client.release(map);
            return 0;
        });
        // clang-format on
    }

    static int getCell(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::ai::InfluenceMapsClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto map = haylen::lua::Stack::read<HaylenHandle>(L, 2);
            const auto column = haylen::lua::Stack::read<std::int32_t>(L, 3);
            const auto row = haylen::lua::Stack::read<std::int32_t>(L, 4);
            const auto result = client.getCell(map, column, row);
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    static int setCell(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::ai::InfluenceMapsClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto map = haylen::lua::Stack::read<HaylenHandle>(L, 2);
            const auto column = haylen::lua::Stack::read<std::int32_t>(L, 3);
            const auto row = haylen::lua::Stack::read<std::int32_t>(L, 4);
            const auto value = haylen::lua::Stack::read<float>(L, 5);
            client.setCell(map, column, row, value);
            return 0;
        });
        // clang-format on
    }

    static int sample(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::ai::InfluenceMapsClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto map = haylen::lua::Stack::read<HaylenHandle>(L, 2);
            const auto position = haylen::lua::Stack::read<haylen::math::Vec2>(L, 3);
            const auto result = client.sample(map, position);
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    static int stamp(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::ai::InfluenceMapsClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto map = haylen::lua::Stack::read<HaylenHandle>(L, 2);
            const auto center = haylen::lua::Stack::read<haylen::math::Vec2>(L, 3);
            const auto strength = haylen::lua::Stack::read<float>(L, 4);
            const auto radius = haylen::lua::Stack::read<float>(L, 5);
            const auto falloff = haylen::lua::Stack::read<haylen::ai::Falloff>(L, 6);
            client.stamp(map, center, strength, radius, falloff);
            return 0;
        });
        // clang-format on
    }

    static int propagate(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::ai::InfluenceMapsClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto map = haylen::lua::Stack::read<HaylenHandle>(L, 2);
            const auto decay = haylen::lua::Stack::read<float>(L, 3);
            const auto momentum = haylen::lua::Stack::read<float>(L, 4);
            client.propagate(map, decay, momentum);
            return 0;
        });
        // clang-format on
    }

    static int scale(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::ai::InfluenceMapsClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto map = haylen::lua::Stack::read<HaylenHandle>(L, 2);
            const auto factor = haylen::lua::Stack::read<float>(L, 3);
            client.scale(map, factor);
            return 0;
        });
        // clang-format on
    }

    static int addMap(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::ai::InfluenceMapsClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto map = haylen::lua::Stack::read<HaylenHandle>(L, 2);
            const auto other = haylen::lua::Stack::read<HaylenHandle>(L, 3);
            const auto weight = haylen::lua::Stack::read<float>(L, 4);
            client.addMap(map, other, weight);
            return 0;
        });
        // clang-format on
    }

    static int fill(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::ai::InfluenceMapsClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto map = haylen::lua::Stack::read<HaylenHandle>(L, 2);
            const auto value = haylen::lua::Stack::read<float>(L, 3);
            client.fill(map, value);
            return 0;
        });
        // clang-format on
    }

    static int findHighest(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::ai::InfluenceMapsClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto map = haylen::lua::Stack::read<HaylenHandle>(L, 2);
            const auto center = haylen::lua::Stack::read<haylen::math::Vec2>(L, 3);
            const auto radius = haylen::lua::Stack::read<float>(L, 4);
            const auto result = client.findHighest(map, center, radius);
            pushAiInfluenceMapsSpot(L, result);
            return 1;
        });
        // clang-format on
    }

    static int findLowest(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::ai::InfluenceMapsClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto map = haylen::lua::Stack::read<HaylenHandle>(L, 2);
            const auto center = haylen::lua::Stack::read<haylen::math::Vec2>(L, 3);
            const auto radius = haylen::lua::Stack::read<float>(L, 4);
            const auto result = client.findLowest(map, center, radius);
            pushAiInfluenceMapsSpot(L, result);
            return 1;
        });
        // clang-format on
    }

    static void pushAiInfluenceMapsSpot(lua_State* L, const haylen::ai::InfluenceMapsClient::Spot& value) {
        lua_createtable(L, 0, 3);
        haylen::lua::Stack::push(L, value.found);
        lua_setfield(L, -2, "found");
        haylen::lua::Stack::push(L, value.position);
        lua_setfield(L, -2, "position");
        haylen::lua::Stack::push(L, value.value);
        lua_setfield(L, -2, "value");
    }

    [[nodiscard]] static haylen::ai::InfluenceMapsClient::Options readAiInfluenceMapsOptions(lua_State* L, int index) {
        haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::ai::InfluenceMapsClient::Options result;
        haylen::lua::ContractValues::readField(L, table, "columns", [&] { result.columns = haylen::lua::Stack::read<std::int32_t>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "rows", [&] { result.rows = haylen::lua::Stack::read<std::int32_t>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "cellSize", [&] { result.cellSize = haylen::lua::Stack::read<float>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "origin", [&] { result.origin = haylen::lua::Stack::read<haylen::math::Vec2>(L, -1); });
        return result;
    }
};

} // namespace haylen::lua::ai
