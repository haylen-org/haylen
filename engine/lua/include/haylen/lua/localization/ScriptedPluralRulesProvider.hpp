// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `93f126c37fd180581e3c56934f2b61c37b23c4731538aa4427b580d938dff963`.
#pragma once

#include <lua.hpp>
#include <string>
#include <string_view>

#include "haylen/localization/PluralRuleClient.hpp"
#include "haylen/localization/PluralRulesProvider.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/ScriptedProvider.hpp"
#include "haylen/lua/Stack.hpp"

namespace haylen::lua::localization {

// The provider of the service `haylen.localization.PluralRules` that a Lua table gives, calling the method of the table with the name of each function. The plural rules that plugins and scripts add for languages, which pick the plural forms of the texts of the catalog in place of the rules of the engine. Rules added for a language serve it and every language under it that has none of its own, so rules of `pt` serve `pt-BR`, and the rules added last answer first.
class ScriptedPluralRulesProvider final : public haylen::localization::PluralRulesProvider, public haylen::lua::ScriptedProvider {
  public:
    ScriptedPluralRulesProvider() noexcept : ScriptedProvider(kName) {}

    static constexpr std::string_view kName = "haylen.localization.PluralRules";

    [[nodiscard]] HaylenObject getProvidedObject() noexcept override {
        return getObject();
    }

    [[nodiscard]] HaylenObject* findProvidedInner() noexcept override {
        return &getInnerObject();
    }

    [[nodiscard]] std::string findMissing(lua_State* L, int index) const override {
        return nameMissing(L, index, {"add", "remove"});
    }

    HaylenHandle add(std::string_view language, haylen::localization::PluralRuleClient rule, HaylenOwner owner) override {
        haylen::lua::ContractValues::Lent lent;
        HaylenHandle result{};
        // clang-format off
        runMethod("add", [&](lua_State* L) {
            haylen::lua::Stack::push(L, language);
            haylen::lua::ContractValues::pushObject(L, rule.getObject(), "haylen.localization.PluralRule", &lent);
            haylen::lua::ContractValues::pushOwner(L, owner);
            callMethod(L, 3, 1);
            result = haylen::lua::Stack::read<HaylenHandle>(L, -1);
        });
        // clang-format on
        return result;
    }

    void remove(HaylenHandle rule) override {
        // clang-format off
        runMethod("remove", [&](lua_State* L) {
            haylen::lua::Stack::push(L, rule);
            callMethod(L, 1, 0);
        });
        // clang-format on
    }
};

} // namespace haylen::lua::localization
