// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `66c4ae4678d5405d398a6b7ae9ebd33251aed82a989b8099b3aca5bb9528becd`.
#pragma once

#include <lua.hpp>
#include <string_view>

#include "haylen/conversation/StepTypeProvider.hpp"
#include "haylen/core/Variant.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/ScriptedProvider.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/VariantConverter.hpp"

namespace haylen::lua::conversation {

// The provider of the interface `haylen.conversation.StepType` that a Lua table gives, calling the method of the table with the name of each function. A kind of step that a plugin or a script adds to conversations, which a step names by the key of the type with its arguments, such as `{"camera.shot": {"target": "smith"}}`, next to an optional `if`. The walk runs the step in its place, and the type sets variables of the walk by its answer.
class ScriptedStepTypeProvider final : public haylen::conversation::StepTypeProvider, public haylen::lua::ScriptedProvider {
  public:
    ScriptedStepTypeProvider() noexcept : ScriptedProvider(kName) {}

    static constexpr std::string_view kName = "haylen.conversation.StepType";

    [[nodiscard]] HaylenObject getProvidedObject() noexcept override {
        return getObject();
    }

    [[nodiscard]] const haylen::core::Variant& run(const haylen::core::Variant& arguments, const haylen::core::Variant& variables) override {
        // clang-format off
        runMethod("run", [&](lua_State* L) {
            haylen::lua::VariantConverter::push(L, arguments);
            haylen::lua::VariantConverter::push(L, variables);
            callMethod(L, 2, 1);
            runResult = haylen::lua::VariantConverter::read(L, -1);
        });
        // clang-format on
        return runResult;
    }

  private:
    haylen::core::Variant runResult;
};

} // namespace haylen::lua::conversation
