// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `43295148160b7f3b434976df677c4710201ff60a788d3cad23ecb1daad1daec6`.
#pragma once

#include <lua.hpp>
#include <string>
#include <string_view>

#include "haylen/localization/PluralRuleClient.hpp"
#include "haylen/localization/PluralRuleProvider.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/ScriptedProvider.hpp"
#include "haylen/lua/Stack.hpp"

namespace haylen::lua::localization {

// The provider of the interface `haylen.localization.PluralRule` that a Lua table gives, calling the method of the table with the name of each function. The plural rules of a language that a plugin or a script adds, which pick the plural category of a count, such as the rules of a language that the engine has no rules for or of a language that a game invents for its world. The catalog asks the rules for every text of a plural form in their language.
class ScriptedPluralRuleProvider final : public haylen::localization::PluralRuleProvider, public haylen::lua::ScriptedProvider {
  public:
    ScriptedPluralRuleProvider() noexcept : ScriptedProvider(kName) {}

    static constexpr std::string_view kName = "haylen.localization.PluralRule";

    [[nodiscard]] HaylenObject getProvidedObject() noexcept override {
        return getObject();
    }

    [[nodiscard]] std::string findMissing(lua_State* L, int index) const override {
        return nameMissing(L, index, {"select", "selectOrdinal"});
    }

    [[nodiscard]] haylen::localization::PluralRuleClient::Category select(double count) override {
        haylen::localization::PluralRuleClient::Category result{};
        // clang-format off
        runMethod("select", [&](lua_State* L) {
            haylen::lua::Stack::push(L, count);
            callMethod(L, 1, 1);
            result = haylen::lua::Stack::read<haylen::localization::PluralRuleClient::Category>(L, -1);
        });
        // clang-format on
        return result;
    }

    [[nodiscard]] haylen::localization::PluralRuleClient::Category selectOrdinal(double count) override {
        haylen::localization::PluralRuleClient::Category result{};
        // clang-format off
        runMethod("selectOrdinal", [&](lua_State* L) {
            haylen::lua::Stack::push(L, count);
            callMethod(L, 1, 1);
            result = haylen::lua::Stack::read<haylen::localization::PluralRuleClient::Category>(L, -1);
        });
        // clang-format on
        return result;
    }
};

} // namespace haylen::lua::localization
