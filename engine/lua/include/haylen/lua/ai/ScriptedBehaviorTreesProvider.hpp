// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `2d9f0ac05998cdd3263df36ad04a59691a808c92f77efbe642e47b4b168d4160`.
#pragma once

#include <lua.hpp>
#include <string>
#include <string_view>

#include "haylen/ai/BehaviorStatus.hpp"
#include "haylen/ai/BehaviorTreesClient.hpp"
#include "haylen/ai/BehaviorTreesProvider.hpp"
#include "haylen/core/Variant.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/ScriptedProvider.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/VariantConverter.hpp"

namespace haylen::lua::ai {

// The provider of the service `haylen.ai.BehaviorTrees` that a Lua table gives, calling the method of the table with the name of each function. The behavior trees that plugins make from descriptions and tick by their handles, and the functions that a node of a plugin calls while it ticks to tick its children and to share the values of the blackboard of its tree.
class ScriptedBehaviorTreesProvider final : public haylen::ai::BehaviorTreesProvider, public haylen::lua::ScriptedProvider {
  public:
    ScriptedBehaviorTreesProvider() noexcept : ScriptedProvider(kName) {}

    static constexpr std::string_view kName = "haylen.ai.BehaviorTrees";

    [[nodiscard]] HaylenObject getProvidedObject() noexcept override {
        return getObject();
    }

    [[nodiscard]] HaylenObject* findProvidedInner() noexcept override {
        return &getInnerObject();
    }

    [[nodiscard]] std::string findMissing(lua_State* L, int index) const override {
        return nameMissing(L, index, {"create", "release", "tick", "reset", "getValue", "setValue", "tickChild", "resetChild", "getNodeValue", "setNodeValue"});
    }

    [[nodiscard]] HaylenHandle create(HaylenOwner owner, const haylen::ai::BehaviorTreesClient::Options& options) override {
        HaylenHandle result{};
        // clang-format off
        runMethod("create", [&](lua_State* L) {
            haylen::lua::ContractValues::pushOwner(L, owner);
            pushAiBehaviorTreesOptions(L, options);
            callMethod(L, 2, 1);
            result = haylen::lua::Stack::read<HaylenHandle>(L, -1);
        });
        // clang-format on
        return result;
    }

    void release(HaylenHandle tree) override {
        // clang-format off
        runMethod("release", [&](lua_State* L) {
            haylen::lua::Stack::push(L, tree);
            callMethod(L, 1, 0);
        });
        // clang-format on
    }

    [[nodiscard]] haylen::ai::BehaviorStatus tick(HaylenHandle tree, float deltaSeconds) override {
        haylen::ai::BehaviorStatus result{};
        // clang-format off
        runMethod("tick", [&](lua_State* L) {
            haylen::lua::Stack::push(L, tree);
            haylen::lua::Stack::push(L, deltaSeconds);
            callMethod(L, 2, 1);
            result = haylen::lua::Stack::read<haylen::ai::BehaviorStatus>(L, -1);
        });
        // clang-format on
        return result;
    }

    void reset(HaylenHandle tree) override {
        // clang-format off
        runMethod("reset", [&](lua_State* L) {
            haylen::lua::Stack::push(L, tree);
            callMethod(L, 1, 0);
        });
        // clang-format on
    }

    [[nodiscard]] const haylen::core::Variant& getValue(HaylenHandle tree, std::string_view key) override {
        // clang-format off
        runMethod("getValue", [&](lua_State* L) {
            haylen::lua::Stack::push(L, tree);
            haylen::lua::Stack::push(L, key);
            callMethod(L, 2, 1);
            getValueResult = haylen::lua::VariantConverter::read(L, -1);
        });
        // clang-format on
        return getValueResult;
    }

    void setValue(HaylenHandle tree, std::string_view key, const haylen::core::Variant& value) override {
        // clang-format off
        runMethod("setValue", [&](lua_State* L) {
            haylen::lua::Stack::push(L, tree);
            haylen::lua::Stack::push(L, key);
            haylen::lua::VariantConverter::push(L, value);
            callMethod(L, 3, 0);
        });
        // clang-format on
    }

    [[nodiscard]] haylen::ai::BehaviorStatus tickChild(std::uint64_t node, std::uint32_t index, float deltaSeconds) override {
        haylen::ai::BehaviorStatus result{};
        // clang-format off
        runMethod("tickChild", [&](lua_State* L) {
            haylen::lua::Stack::push(L, node);
            haylen::lua::Stack::push(L, index);
            haylen::lua::Stack::push(L, deltaSeconds);
            callMethod(L, 3, 1);
            result = haylen::lua::Stack::read<haylen::ai::BehaviorStatus>(L, -1);
        });
        // clang-format on
        return result;
    }

    void resetChild(std::uint64_t node, std::uint32_t index) override {
        // clang-format off
        runMethod("resetChild", [&](lua_State* L) {
            haylen::lua::Stack::push(L, node);
            haylen::lua::Stack::push(L, index);
            callMethod(L, 2, 0);
        });
        // clang-format on
    }

    [[nodiscard]] const haylen::core::Variant& getNodeValue(std::uint64_t node, std::string_view key) override {
        // clang-format off
        runMethod("getNodeValue", [&](lua_State* L) {
            haylen::lua::Stack::push(L, node);
            haylen::lua::Stack::push(L, key);
            callMethod(L, 2, 1);
            getNodeValueResult = haylen::lua::VariantConverter::read(L, -1);
        });
        // clang-format on
        return getNodeValueResult;
    }

    void setNodeValue(std::uint64_t node, std::string_view key, const haylen::core::Variant& value) override {
        // clang-format off
        runMethod("setNodeValue", [&](lua_State* L) {
            haylen::lua::Stack::push(L, node);
            haylen::lua::Stack::push(L, key);
            haylen::lua::VariantConverter::push(L, value);
            callMethod(L, 3, 0);
        });
        // clang-format on
    }

  private:
    static void pushAiBehaviorTreesOptions(lua_State* L, const haylen::ai::BehaviorTreesClient::Options& value) {
        lua_createtable(L, 0, 2);
        haylen::lua::VariantConverter::push(L, value.description);
        lua_setfield(L, -2, "description");
        haylen::lua::VariantConverter::push(L, value.blackboard);
        lua_setfield(L, -2, "blackboard");
    }

    haylen::core::Variant getValueResult;
    haylen::core::Variant getNodeValueResult;
};

} // namespace haylen::lua::ai
