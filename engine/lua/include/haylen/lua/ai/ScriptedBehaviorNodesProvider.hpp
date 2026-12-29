// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `e2dc2e65e82bd697cda1a3c638ba765ad02e9b6a1e24193ea8b36fc2c3794347`.
#pragma once

#include <lua.hpp>
#include <string>
#include <string_view>

#include "haylen/ai/BehaviorNodeClient.hpp"
#include "haylen/ai/BehaviorNodesProvider.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/ScriptedProvider.hpp"
#include "haylen/lua/Stack.hpp"

namespace haylen::lua::ai {

// The provider of the service `haylen.ai.BehaviorNodes` that a Lua table gives, calling the method of the table with the name of each function. The kinds of nodes of behavior trees that plugins add by name, which the descriptions of trees name as the kind of a node.
class ScriptedBehaviorNodesProvider final : public haylen::ai::BehaviorNodesProvider, public haylen::lua::ScriptedProvider {
  public:
    ScriptedBehaviorNodesProvider() noexcept : ScriptedProvider(kName) {}

    static constexpr std::string_view kName = "haylen.ai.BehaviorNodes";

    [[nodiscard]] HaylenObject getProvidedObject() noexcept override {
        return getObject();
    }

    [[nodiscard]] HaylenObject* findProvidedInner() noexcept override {
        return &getInnerObject();
    }

    [[nodiscard]] std::string findMissing(lua_State* L, int index) const override {
        return nameMissing(L, index, {"add", "remove", "find"});
    }

    HaylenHandle add(std::string_view name, haylen::ai::BehaviorNodeClient entry, HaylenOwner owner) override {
        haylen::lua::ContractValues::Lent lent;
        HaylenHandle result{};
        // clang-format off
        runMethod("add", [&](lua_State* L) {
            haylen::lua::Stack::push(L, name);
            haylen::lua::ContractValues::pushObject(L, entry.getObject(), "haylen.ai.BehaviorNode", &lent);
            haylen::lua::ContractValues::pushOwner(L, owner);
            callMethod(L, 3, 1);
            result = haylen::lua::Stack::read<HaylenHandle>(L, -1);
        });
        // clang-format on
        return result;
    }

    void remove(HaylenHandle entry) override {
        // clang-format off
        runMethod("remove", [&](lua_State* L) {
            haylen::lua::Stack::push(L, entry);
            callMethod(L, 1, 0);
        });
        // clang-format on
    }

    [[nodiscard]] haylen::ai::BehaviorNodeClient find(std::string_view name) override {
        haylen::ai::BehaviorNodeClient result{};
        // clang-format off
        runMethod("find", [&](lua_State* L) {
            haylen::lua::Stack::push(L, name);
            callMethod(L, 1, 1);
            result = readAiBehaviorNodeObject(L, -1);
        });
        // clang-format on
        return result;
    }

  private:
    [[nodiscard]] static haylen::ai::BehaviorNodeClient readAiBehaviorNodeObject(lua_State* L, int index) {
        HaylenObject object{};
        if (haylen::lua::ContractValues::testObject(L, index, "haylen.ai.BehaviorNode", object)) {
            return haylen::ai::BehaviorNodeClient(object);
        }
        haylen::lua::ContractValues::refuseObject(L, index, "haylen.ai.BehaviorNode", "The interface \"haylen.ai.BehaviorNode\" stays out of Lua. Scripts write the leaves of their trees as functions of the description, which run in the Lua state, so a kind of node that trees find by name is a part of plugins of native code, which scripts name with `ai.node`. Implement it in the engine part of the plugin.");
        return haylen::ai::BehaviorNodeClient();
    }
};

} // namespace haylen::lua::ai
