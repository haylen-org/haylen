// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `fbf1121500b5144da02dc2c2d2ed02b15820269872eb863f0afeb37948190e50`.
#pragma once

#include <lua.hpp>
#include <string>
#include <string_view>

#include "haylen/ai/MachineStateClient.hpp"
#include "haylen/ai/StateMachinesClient.hpp"
#include "haylen/ai/StateMachinesProvider.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/ScriptedProvider.hpp"
#include "haylen/lua/Stack.hpp"

namespace haylen::lua::ai {

// The provider of the service `haylen.ai.StateMachines` that a Lua table gives, calling the method of the table with the name of each function. The state machines that plugins make and drive by their handles, which run one named state at a time.
class ScriptedStateMachinesProvider final : public haylen::ai::StateMachinesProvider, public haylen::lua::ScriptedProvider {
  public:
    ScriptedStateMachinesProvider() noexcept : ScriptedProvider(kName) {}

    static constexpr std::string_view kName = "haylen.ai.StateMachines";

    [[nodiscard]] HaylenObject getProvidedObject() noexcept override {
        return getObject();
    }

    [[nodiscard]] HaylenObject* findProvidedInner() noexcept override {
        return &getInnerObject();
    }

    [[nodiscard]] std::string findMissing(lua_State* L, int index) const override {
        return nameMissing(L, index, {"create", "release", "addState", "change", "update", "getCurrent", "getPrevious", "getElapsed"});
    }

    [[nodiscard]] HaylenHandle create(HaylenOwner owner, const haylen::ai::StateMachinesClient::Options& options) override {
        HaylenHandle result{};
        // clang-format off
        runMethod("create", [&](lua_State* L) {
            haylen::lua::ContractValues::pushOwner(L, owner);
            pushAiStateMachinesOptions(L, options);
            callMethod(L, 2, 1);
            result = haylen::lua::Stack::read<HaylenHandle>(L, -1);
        });
        // clang-format on
        return result;
    }

    void release(HaylenHandle machine) override {
        // clang-format off
        runMethod("release", [&](lua_State* L) {
            haylen::lua::Stack::push(L, machine);
            callMethod(L, 1, 0);
        });
        // clang-format on
    }

    void addState(HaylenHandle machine, std::string_view name, haylen::ai::MachineStateClient state) override {
        haylen::lua::ContractValues::Lent lent;
        // clang-format off
        runMethod("addState", [&](lua_State* L) {
            haylen::lua::Stack::push(L, machine);
            haylen::lua::Stack::push(L, name);
            haylen::lua::ContractValues::pushObject(L, state.getObject(), "haylen.ai.MachineState", &lent);
            callMethod(L, 3, 0);
        });
        // clang-format on
    }

    void change(HaylenHandle machine, std::string_view name) override {
        // clang-format off
        runMethod("change", [&](lua_State* L) {
            haylen::lua::Stack::push(L, machine);
            haylen::lua::Stack::push(L, name);
            callMethod(L, 2, 0);
        });
        // clang-format on
    }

    void update(HaylenHandle machine, float deltaSeconds) override {
        // clang-format off
        runMethod("update", [&](lua_State* L) {
            haylen::lua::Stack::push(L, machine);
            haylen::lua::Stack::push(L, deltaSeconds);
            callMethod(L, 2, 0);
        });
        // clang-format on
    }

    [[nodiscard]] std::string_view getCurrent(HaylenHandle machine) override {
        results.clear();
        std::string_view result{};
        // clang-format off
        runMethod("getCurrent", [&](lua_State* L) {
            haylen::lua::Stack::push(L, machine);
            callMethod(L, 1, 1);
            result = results.keepText(haylen::lua::Stack::read<std::string_view>(L, -1));
        });
        // clang-format on
        return result;
    }

    [[nodiscard]] std::string_view getPrevious(HaylenHandle machine) override {
        results.clear();
        std::string_view result{};
        // clang-format off
        runMethod("getPrevious", [&](lua_State* L) {
            haylen::lua::Stack::push(L, machine);
            callMethod(L, 1, 1);
            result = results.keepText(haylen::lua::Stack::read<std::string_view>(L, -1));
        });
        // clang-format on
        return result;
    }

    [[nodiscard]] double getElapsed(HaylenHandle machine) override {
        double result{};
        // clang-format off
        runMethod("getElapsed", [&](lua_State* L) {
            haylen::lua::Stack::push(L, machine);
            callMethod(L, 1, 1);
            result = haylen::lua::Stack::read<double>(L, -1);
        });
        // clang-format on
        return result;
    }

  private:
    static void pushAiStateMachinesOptions(lua_State* L, const haylen::ai::StateMachinesClient::Options& value) {
        lua_createtable(L, 0, 1);
        haylen::lua::Stack::push(L, value.initial);
        lua_setfield(L, -2, "initial");
    }

    haylen::lua::ContractValues::Storage results;
};

} // namespace haylen::lua::ai
