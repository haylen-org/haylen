// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `1c67c4407632496768b2b88693c22ff2b308594daabc16eca97d49ef06e3850d`.
#pragma once

#include <lua.hpp>
#include <string>
#include <string_view>

#include "haylen/conversation/FunctionProvider.hpp"
#include "haylen/core/Variant.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/ScriptedProvider.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/VariantConverter.hpp"

namespace haylen::lua::conversation {

// The provider of the interface `haylen.conversation.Function` that a Lua table gives, calling the method of the table with the name of each function. A function that a plugin or a script adds to the expressions of conversations, which a condition or an assignment calls by its name with its arguments in parentheses, such as `quests.done("find-key")` or `has("lamp", 2)`.
class ScriptedFunctionProvider final : public haylen::conversation::FunctionProvider, public haylen::lua::ScriptedProvider {
  public:
    ScriptedFunctionProvider() noexcept : ScriptedProvider(kName) {}

    static constexpr std::string_view kName = "haylen.conversation.Function";

    [[nodiscard]] HaylenObject getProvidedObject() noexcept override {
        return getObject();
    }

    [[nodiscard]] std::string findMissing(lua_State* L, int index) const override {
        return nameMissing(L, index, {"call"});
    }

    [[nodiscard]] const haylen::core::Variant& call(const haylen::core::Variant& arguments) override {
        // clang-format off
        runMethod("call", [&](lua_State* L) {
            haylen::lua::VariantConverter::push(L, arguments);
            callMethod(L, 1, 1);
            callResult = haylen::lua::VariantConverter::read(L, -1);
        });
        // clang-format on
        return callResult;
    }

  private:
    haylen::core::Variant callResult;
};

} // namespace haylen::lua::conversation
