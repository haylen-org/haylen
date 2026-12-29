// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `139f3ebf588fb6e902dd55dec7747673b8f08843bc993971eae3b493a1cbfb8b`.
#pragma once

#include <lua.hpp>
#include <string>
#include <string_view>

#include "haylen/conversation/StepTypeClient.hpp"
#include "haylen/conversation/StepTypesProvider.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/ScriptedProvider.hpp"
#include "haylen/lua/Stack.hpp"

namespace haylen::lua::conversation {

// The provider of the service `haylen.conversation.StepTypes` that a Lua table gives, calling the method of the table with the name of each function. The kinds of steps that plugins and scripts add to conversations, which a step names by their keys while their owners last.
class ScriptedStepTypesProvider final : public haylen::conversation::StepTypesProvider, public haylen::lua::ScriptedProvider {
  public:
    ScriptedStepTypesProvider() noexcept : ScriptedProvider(kName) {}

    static constexpr std::string_view kName = "haylen.conversation.StepTypes";

    [[nodiscard]] HaylenObject getProvidedObject() noexcept override {
        return getObject();
    }

    [[nodiscard]] HaylenObject* findProvidedInner() noexcept override {
        return &getInnerObject();
    }

    [[nodiscard]] std::string findMissing(lua_State* L, int index) const override {
        return nameMissing(L, index, {"add", "remove"});
    }

    HaylenHandle add(std::string_view key, haylen::conversation::StepTypeClient type, HaylenOwner owner) override {
        haylen::lua::ContractValues::Lent lent;
        HaylenHandle result{};
        // clang-format off
        runMethod("add", [&](lua_State* L) {
            haylen::lua::Stack::push(L, key);
            haylen::lua::ContractValues::pushObject(L, type.getObject(), "haylen.conversation.StepType", &lent);
            haylen::lua::ContractValues::pushOwner(L, owner);
            callMethod(L, 3, 1);
            result = haylen::lua::Stack::read<HaylenHandle>(L, -1);
        });
        // clang-format on
        return result;
    }

    void remove(HaylenHandle type) override {
        // clang-format off
        runMethod("remove", [&](lua_State* L) {
            haylen::lua::Stack::push(L, type);
            callMethod(L, 1, 0);
        });
        // clang-format on
    }
};

} // namespace haylen::lua::conversation
