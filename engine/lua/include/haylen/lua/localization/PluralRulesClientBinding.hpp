// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `6a062d27555099b9269028b6dcb1526ec47290250eb8033101e70aeba9326530`.
#pragma once

#include <array>
#include <lua.hpp>
#include <memory>
#include <string>

#include "haylen/localization/PluralRuleClient.hpp"
#include "haylen/localization/PluralRulesClient.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/Reference.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/localization/ScriptedPluralRuleProvider.hpp"

namespace haylen::lua::localization {

// The client of the service `haylen.localization.PluralRules` for scripts, a userdata whose methods call the functions of the object that the C++ layer handed over. The plural rules that plugins and scripts add for languages, which pick the plural forms of the texts of the catalog in place of the rules of the engine. Rules added for a language serve it and every language under it that has none of its own, so rules of `pt` serve `pt-BR`, and the rules added last answer first.
class PluralRulesClientBinding final {
  public:
    static constexpr const char* kMetatable = "haylen.localization.PluralRules";

    // The methods of the client, which `lua::ContractClients::install` puts in its metatable.
    [[nodiscard]] static const luaL_Reg* getMethods() noexcept {
        static constexpr std::array<luaL_Reg, 3> methods{{
            {"add", &add},
            {"remove", &remove},
            {nullptr, nullptr},
        }};
        return methods.data();
    }

  private:
    static int add(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::localization::PluralRulesClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto language = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, 2));
            const auto rule = readLocalizationPluralRuleObject(L, 3, storage);
            const auto owner = haylen::lua::ContractValues::readOwner(L, 4);
            storage.keepUntilEnd(L, owner);
            const auto result = client.add(language, rule, owner);
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    static int remove(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::localization::PluralRulesClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto rule = haylen::lua::Stack::read<HaylenHandle>(L, 2);
            client.remove(rule);
            return 0;
        });
        // clang-format on
    }

    [[nodiscard]] static haylen::localization::PluralRuleClient readLocalizationPluralRuleObject(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        HaylenObject object{};
        if (haylen::lua::ContractValues::testObject(L, index, "haylen.localization.PluralRule", object)) {
            return haylen::localization::PluralRuleClient(object);
        }
        if (lua_istable(L, index)) {
            auto provider = std::make_unique<haylen::lua::localization::ScriptedPluralRuleProvider>();
            if (const std::string missing = provider->findMissing(L, index); !missing.empty()) {
                haylen::lua::ContractValues::refuseIncomplete(L, index, "haylen.localization.PluralRule", missing);
            }
            provider->bindTable(haylen::lua::Reference(L, index));
            const HaylenObject made = provider->getProvidedObject();
            storage.keepProvider(std::move(provider));
            return haylen::localization::PluralRuleClient(made);
        }
        haylen::lua::ContractValues::refuseObject(L, index, "haylen.localization.PluralRule");
        return haylen::localization::PluralRuleClient();
    }
};

} // namespace haylen::lua::localization
