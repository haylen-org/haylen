// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `6d436d99766e3e9d9c0fbe0cc3c356f305f9e192eba04be6217bbf622a79af34`.
#pragma once

#include <array>
#include <lua.hpp>

#include "haylen/ai/CurveShapeClient.hpp"
#include "haylen/ai/UtilitySelectorsClient.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/Stack.hpp"

namespace haylen::lua::ai {

// The client of the service `haylen.ai.UtilitySelectors` for scripts, a userdata whose methods call the functions of the object that the C++ layer handed over. The utility selectors that plugins make and drive by their handles, which score each option by the product of its considerations and choose the best one. The plugin sets the input of each consideration before it scores.
class UtilitySelectorsClientBinding final {
  public:
    static constexpr const char* kMetatable = "haylen.ai.UtilitySelectors";

    // The methods of the client, which `lua::ContractClients::install` puts in its metatable.
    [[nodiscard]] static const luaL_Reg* getMethods() noexcept {
        static constexpr std::array<luaL_Reg, 8> methods{{
            {"create", &create},
            {"release", &release},
            {"addOption", &addOption},
            {"addConsideration", &addConsideration},
            {"setInput", &setInput},
            {"score", &score},
            {"choose", &choose},
            {nullptr, nullptr},
        }};
        return methods.data();
    }

  private:
    static int create(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::ai::UtilitySelectorsClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto owner = haylen::lua::ContractValues::readOwner(L, 2);
            const auto options = readAiUtilitySelectorsOptions(L, 3);
            const auto result = client.create(owner, options);
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    static int release(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::ai::UtilitySelectorsClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto selector = haylen::lua::Stack::read<HaylenHandle>(L, 2);
            client.release(selector);
            return 0;
        });
        // clang-format on
    }

    static int addOption(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::ai::UtilitySelectorsClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto selector = haylen::lua::Stack::read<HaylenHandle>(L, 2);
            const auto name = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, 3));
            const auto weight = haylen::lua::Stack::read<float>(L, 4);
            const auto result = client.addOption(selector, name, weight);
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    static int addConsideration(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::ai::UtilitySelectorsClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto selector = haylen::lua::Stack::read<HaylenHandle>(L, 2);
            const auto option = haylen::lua::Stack::read<std::uint32_t>(L, 3);
            const auto consideration = readAiUtilitySelectorsConsideration(L, 4, storage);
            const auto result = client.addConsideration(selector, option, consideration);
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    static int setInput(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::ai::UtilitySelectorsClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto selector = haylen::lua::Stack::read<HaylenHandle>(L, 2);
            const auto option = haylen::lua::Stack::read<std::uint32_t>(L, 3);
            const auto consideration = haylen::lua::Stack::read<std::uint32_t>(L, 4);
            const auto value = haylen::lua::Stack::read<float>(L, 5);
            client.setInput(selector, option, consideration, value);
            return 0;
        });
        // clang-format on
    }

    static int score(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::ai::UtilitySelectorsClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto selector = haylen::lua::Stack::read<HaylenHandle>(L, 2);
            const auto option = haylen::lua::Stack::read<std::uint32_t>(L, 3);
            const auto result = client.score(selector, option);
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    static int choose(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::ai::UtilitySelectorsClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto selector = haylen::lua::Stack::read<HaylenHandle>(L, 2);
            const auto result = client.choose(selector);
            pushAiUtilitySelectorsChoice(L, result);
            return 1;
        });
        // clang-format on
    }

    static void pushAiUtilitySelectorsChoice(lua_State* L, const haylen::ai::UtilitySelectorsClient::Choice& value) {
        lua_createtable(L, 0, 3);
        haylen::lua::Stack::push(L, value.found);
        lua_setfield(L, -2, "found");
        haylen::lua::Stack::push(L, value.option);
        lua_setfield(L, -2, "option");
        haylen::lua::Stack::push(L, value.score);
        lua_setfield(L, -2, "score");
    }

    [[nodiscard]] static haylen::ai::CurveShapeClient::Curve readAiCurveShapeCurve(lua_State* L, int index) {
        luaL_checktype(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::ai::CurveShapeClient::Curve result;
        lua_getfield(L, table, "slope");
        if (!lua_isnil(L, -1)) {
            result.slope = haylen::lua::Stack::read<float>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "exponent");
        if (!lua_isnil(L, -1)) {
            result.exponent = haylen::lua::Stack::read<float>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "shift");
        if (!lua_isnil(L, -1)) {
            result.shift = haylen::lua::Stack::read<float>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "offset");
        if (!lua_isnil(L, -1)) {
            result.offset = haylen::lua::Stack::read<float>(L, -1);
        }
        lua_pop(L, 1);
        return result;
    }

    [[nodiscard]] static haylen::ai::UtilitySelectorsClient::Consideration readAiUtilitySelectorsConsideration(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        luaL_checktype(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::ai::UtilitySelectorsClient::Consideration result;
        lua_getfield(L, table, "name");
        if (!lua_isnil(L, -1)) {
            result.name = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, -1));
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "minimum");
        if (!lua_isnil(L, -1)) {
            result.minimum = haylen::lua::Stack::read<float>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "maximum");
        if (!lua_isnil(L, -1)) {
            result.maximum = haylen::lua::Stack::read<float>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "shape");
        if (!lua_isnil(L, -1)) {
            result.shape = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, -1));
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "curve");
        if (!lua_isnil(L, -1)) {
            result.curve = readAiCurveShapeCurve(L, -1);
        }
        lua_pop(L, 1);
        return result;
    }

    [[nodiscard]] static haylen::ai::UtilitySelectorsClient::Options readAiUtilitySelectorsOptions(lua_State* L, int index) {
        luaL_checktype(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::ai::UtilitySelectorsClient::Options result;
        lua_getfield(L, table, "tolerance");
        if (!lua_isnil(L, -1)) {
            result.tolerance = haylen::lua::Stack::read<float>(L, -1);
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

} // namespace haylen::lua::ai
