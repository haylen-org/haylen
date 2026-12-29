// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `f52210e29beb3a0cbfd01185d94d628eceacb5f4c2334746b1882f04395e4385`.
#pragma once

#include <lua.hpp>
#include <string>
#include <string_view>

#include "haylen/ai/CurveShapeClient.hpp"
#include "haylen/ai/UtilitySelectorsClient.hpp"
#include "haylen/ai/UtilitySelectorsProvider.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/ScriptedProvider.hpp"
#include "haylen/lua/Stack.hpp"

namespace haylen::lua::ai {

// The provider of the service `haylen.ai.UtilitySelectors` that a Lua table gives, calling the method of the table with the name of each function. The utility selectors that plugins make and drive by their handles, which score each option by the product of its considerations times its weight and choose the best one. Each consideration counts a little more than its own value the more considerations its option has, so an option does not fall behind for having many. The plugin sets the input of each consideration before it scores.
class ScriptedUtilitySelectorsProvider final : public haylen::ai::UtilitySelectorsProvider, public haylen::lua::ScriptedProvider {
  public:
    ScriptedUtilitySelectorsProvider() noexcept : ScriptedProvider(kName) {}

    static constexpr std::string_view kName = "haylen.ai.UtilitySelectors";

    [[nodiscard]] HaylenObject getProvidedObject() noexcept override {
        return getObject();
    }

    [[nodiscard]] HaylenObject* findProvidedInner() noexcept override {
        return &getInnerObject();
    }

    [[nodiscard]] std::string findMissing(lua_State* L, int index) const override {
        return nameMissing(L, index, {"create", "release", "addOption", "addConsideration", "setInput", "score", "choose"});
    }

    [[nodiscard]] HaylenHandle create(HaylenOwner owner, const haylen::ai::UtilitySelectorsClient::Options& options) override {
        HaylenHandle result{};
        // clang-format off
        runMethod("create", [&](lua_State* L) {
            haylen::lua::ContractValues::pushOwner(L, owner);
            pushAiUtilitySelectorsOptions(L, options);
            callMethod(L, 2, 1);
            result = haylen::lua::Stack::read<HaylenHandle>(L, -1);
        });
        // clang-format on
        return result;
    }

    void release(HaylenHandle selector) override {
        // clang-format off
        runMethod("release", [&](lua_State* L) {
            haylen::lua::Stack::push(L, selector);
            callMethod(L, 1, 0);
        });
        // clang-format on
    }

    [[nodiscard]] std::uint32_t addOption(HaylenHandle selector, std::string_view name, float weight) override {
        std::uint32_t result{};
        // clang-format off
        runMethod("addOption", [&](lua_State* L) {
            haylen::lua::Stack::push(L, selector);
            haylen::lua::Stack::push(L, name);
            haylen::lua::Stack::push(L, weight);
            callMethod(L, 3, 1);
            result = haylen::lua::Stack::read<std::uint32_t>(L, -1);
        });
        // clang-format on
        return result;
    }

    [[nodiscard]] std::uint32_t addConsideration(HaylenHandle selector, std::uint32_t option, const haylen::ai::UtilitySelectorsClient::Consideration& consideration) override {
        std::uint32_t result{};
        // clang-format off
        runMethod("addConsideration", [&](lua_State* L) {
            haylen::lua::Stack::push(L, selector);
            haylen::lua::Stack::push(L, option);
            pushAiUtilitySelectorsConsideration(L, consideration);
            callMethod(L, 3, 1);
            result = haylen::lua::Stack::read<std::uint32_t>(L, -1);
        });
        // clang-format on
        return result;
    }

    void setInput(HaylenHandle selector, std::uint32_t option, std::uint32_t consideration, float value) override {
        // clang-format off
        runMethod("setInput", [&](lua_State* L) {
            haylen::lua::Stack::push(L, selector);
            haylen::lua::Stack::push(L, option);
            haylen::lua::Stack::push(L, consideration);
            haylen::lua::Stack::push(L, value);
            callMethod(L, 4, 0);
        });
        // clang-format on
    }

    [[nodiscard]] float score(HaylenHandle selector, std::uint32_t option) override {
        float result{};
        // clang-format off
        runMethod("score", [&](lua_State* L) {
            haylen::lua::Stack::push(L, selector);
            haylen::lua::Stack::push(L, option);
            callMethod(L, 2, 1);
            result = haylen::lua::Stack::read<float>(L, -1);
        });
        // clang-format on
        return result;
    }

    [[nodiscard]] haylen::ai::UtilitySelectorsClient::Choice choose(HaylenHandle selector) override {
        haylen::ai::UtilitySelectorsClient::Choice result{};
        // clang-format off
        runMethod("choose", [&](lua_State* L) {
            haylen::lua::Stack::push(L, selector);
            callMethod(L, 1, 1);
            result = readAiUtilitySelectorsChoice(L, -1);
        });
        // clang-format on
        return result;
    }

  private:
    static void pushAiCurveShapeCurve(lua_State* L, const haylen::ai::CurveShapeClient::Curve& value) {
        lua_createtable(L, 0, 4);
        haylen::lua::Stack::push(L, value.slope);
        lua_setfield(L, -2, "slope");
        haylen::lua::Stack::push(L, value.exponent);
        lua_setfield(L, -2, "exponent");
        haylen::lua::Stack::push(L, value.shift);
        lua_setfield(L, -2, "shift");
        haylen::lua::Stack::push(L, value.offset);
        lua_setfield(L, -2, "offset");
    }

    static void pushAiUtilitySelectorsConsideration(lua_State* L, const haylen::ai::UtilitySelectorsClient::Consideration& value) {
        lua_createtable(L, 0, 5);
        haylen::lua::Stack::push(L, value.name);
        lua_setfield(L, -2, "name");
        haylen::lua::Stack::push(L, value.min);
        lua_setfield(L, -2, "min");
        haylen::lua::Stack::push(L, value.max);
        lua_setfield(L, -2, "max");
        haylen::lua::Stack::push(L, value.shape);
        lua_setfield(L, -2, "shape");
        pushAiCurveShapeCurve(L, value.curve);
        lua_setfield(L, -2, "curve");
    }

    static void pushAiUtilitySelectorsOptions(lua_State* L, const haylen::ai::UtilitySelectorsClient::Options& value) {
        lua_createtable(L, 0, 2);
        haylen::lua::Stack::push(L, value.tolerance);
        lua_setfield(L, -2, "tolerance");
        haylen::lua::Stack::push(L, value.seed);
        lua_setfield(L, -2, "seed");
    }

    [[nodiscard]] static haylen::ai::UtilitySelectorsClient::Choice readAiUtilitySelectorsChoice(lua_State* L, int index) {
        haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::ai::UtilitySelectorsClient::Choice result;
        haylen::lua::ContractValues::readField(L, table, "found", [&] { result.found = haylen::lua::Stack::read<bool>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "option", [&] { result.option = haylen::lua::Stack::read<std::uint32_t>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "score", [&] { result.score = haylen::lua::Stack::read<float>(L, -1); });
        return result;
    }
};

} // namespace haylen::lua::ai
