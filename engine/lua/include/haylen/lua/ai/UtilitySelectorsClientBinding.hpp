// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `df6920b06200de18ad2f4dc72cb40c111805599e1cef137c477773dc56ad18ac`.
#pragma once

#include <array>
#include <lua.hpp>

#include "haylen/ai/CurveShapeClient.hpp"
#include "haylen/ai/UtilitySelectorsClient.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/Stack.hpp"

namespace haylen::lua::ai {

// The client of the service `haylen.ai.UtilitySelectors` for scripts, a userdata whose methods call the functions of the object that the C++ layer handed over. The utility selectors that plugins make and drive by their handles, which score each option by the product of its considerations times its weight and choose the best one. Each consideration counts a little more than its own value the more considerations its option has, so an option does not fall behind for having many. The plugin sets the input of each consideration before it scores.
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
        haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::ai::CurveShapeClient::Curve result;
        haylen::lua::ContractValues::readField(L, table, "slope", [&] { result.slope = haylen::lua::Stack::read<float>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "exponent", [&] { result.exponent = haylen::lua::Stack::read<float>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "shift", [&] { result.shift = haylen::lua::Stack::read<float>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "offset", [&] { result.offset = haylen::lua::Stack::read<float>(L, -1); });
        return result;
    }

    [[nodiscard]] static haylen::ai::UtilitySelectorsClient::Consideration readAiUtilitySelectorsConsideration(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::ai::UtilitySelectorsClient::Consideration result;
        haylen::lua::ContractValues::readField(L, table, "name", [&] { result.name = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, -1)); });
        haylen::lua::ContractValues::readField(L, table, "minimum", [&] { result.minimum = haylen::lua::Stack::read<float>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "maximum", [&] { result.maximum = haylen::lua::Stack::read<float>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "shape", [&] { result.shape = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, -1)); });
        haylen::lua::ContractValues::readField(L, table, "curve", [&] { result.curve = readAiCurveShapeCurve(L, -1); });
        return result;
    }

    [[nodiscard]] static haylen::ai::UtilitySelectorsClient::Options readAiUtilitySelectorsOptions(lua_State* L, int index) {
        haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::ai::UtilitySelectorsClient::Options result;
        haylen::lua::ContractValues::readField(L, table, "tolerance", [&] { result.tolerance = haylen::lua::Stack::read<float>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "seed", [&] { result.seed = haylen::lua::Stack::read<std::uint64_t>(L, -1); });
        return result;
    }
};

} // namespace haylen::lua::ai
