// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `5988c6043dc48774c78047a37faa50a739b7e322c9a667d33e9e3834eebd9259`.
#pragma once

#include <array>
#include <lua.hpp>

#include "haylen/conversation/FunctionClient.hpp"
#include "haylen/core/Variant.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/VariantConverter.hpp"

namespace haylen::lua::conversation {

// The client of the interface `haylen.conversation.Function` for scripts, a userdata whose methods call the functions of the object that the C++ layer handed over. A function that a plugin or a script adds to the expressions of conversations, which a condition or an assignment calls by its name with its arguments in parentheses, such as `quests.done("find-key")` or `has("lamp", 2)`.
class FunctionClientBinding final {
  public:
    static constexpr const char* kMetatable = "haylen.conversation.Function";

    // The methods of the client, which `lua::ContractClients::install` puts in its metatable.
    [[nodiscard]] static const luaL_Reg* getMethods() noexcept {
        static constexpr std::array<luaL_Reg, 2> methods{{
            {"call", &call},
            {nullptr, nullptr},
        }};
        return methods.data();
    }

  private:
    static int call(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::conversation::FunctionClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto arguments = haylen::lua::VariantConverter::read(L, 2);
            const auto result = client.call(arguments);
            haylen::lua::VariantConverter::push(L, result);
            return 1;
        });
        // clang-format on
    }
};

} // namespace haylen::lua::conversation
