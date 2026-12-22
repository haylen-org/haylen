// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `056b54274628679aa0ab5949e258a828b0580f6e32a4dec397d6471bba206201`.
#pragma once

#include <array>
#include <lua.hpp>

#include "haylen/localization/PluralRuleClient.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/Stack.hpp"

namespace haylen::lua::localization {

// The client of the interface `haylen.localization.PluralRule` for scripts, a userdata whose methods call the functions of the object that the C++ layer handed over. The plural rules of a language that a plugin or a script adds, which pick the plural category of a count, such as the rules of a language that the engine has no rules for or of a language that a game invents for its world. The catalog asks the rules for every text of a plural form in their language.
class PluralRuleClientBinding final {
  public:
    static constexpr const char* kMetatable = "haylen.localization.PluralRule";

    // The methods of the client, which `lua::ContractClients::install` puts in its metatable.
    [[nodiscard]] static const luaL_Reg* getMethods() noexcept {
        static constexpr std::array<luaL_Reg, 3> methods{{
            {"select", &select},
            {"selectOrdinal", &selectOrdinal},
            {nullptr, nullptr},
        }};
        return methods.data();
    }

  private:
    static int select(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::localization::PluralRuleClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto count = haylen::lua::Stack::read<double>(L, 2);
            const auto result = client.select(count);
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    static int selectOrdinal(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::localization::PluralRuleClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto count = haylen::lua::Stack::read<double>(L, 2);
            const auto result = client.selectOrdinal(count);
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }
};

} // namespace haylen::lua::localization
