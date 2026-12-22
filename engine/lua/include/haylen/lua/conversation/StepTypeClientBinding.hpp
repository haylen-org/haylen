// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `813aaebe0720d6aa081388da57143f4abcdb6e8cc5f644de689c402c5d95631d`.
#pragma once

#include <array>
#include <lua.hpp>

#include "haylen/conversation/StepTypeClient.hpp"
#include "haylen/core/Variant.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/VariantConverter.hpp"

namespace haylen::lua::conversation {

// The client of the interface `haylen.conversation.StepType` for scripts, a userdata whose methods call the functions of the object that the C++ layer handed over. A kind of step that a plugin or a script adds to conversations, which a step names by the key of the type with its arguments, such as `{"camera.shot": {"target": "smith"}}`, next to an optional `if`. The walk runs the step in its place, and the type sets variables of the walk by its answer.
class StepTypeClientBinding final {
  public:
    static constexpr const char* kMetatable = "haylen.conversation.StepType";

    // The methods of the client, which `lua::ContractClients::install` puts in its metatable.
    [[nodiscard]] static const luaL_Reg* getMethods() noexcept {
        static constexpr std::array<luaL_Reg, 2> methods{{
            {"run", &run},
            {nullptr, nullptr},
        }};
        return methods.data();
    }

  private:
    static int run(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::conversation::StepTypeClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto arguments = haylen::lua::VariantConverter::read(L, 2);
            const auto variables = haylen::lua::VariantConverter::read(L, 3);
            const auto result = client.run(arguments, variables);
            haylen::lua::VariantConverter::push(L, result);
            return 1;
        });
        // clang-format on
    }
};

} // namespace haylen::lua::conversation
