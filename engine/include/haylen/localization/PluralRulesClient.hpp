// The command "haylen engine contract" generates this file from `engine/contract/localization.json`, and the digest of the rest of the file is `8de9e6b1f46371bdf728b436a9adfe456f214239165d0ea2474dddfd1c233600`.
#pragma once

#include <cstdint>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenLocalization.h"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/localization/PluralRuleClient.hpp"

namespace haylen::localization {

// The client of the service `haylen.localization.PluralRules`, which calls the table of its provider. The plural rules that plugins and scripts add for languages, which pick the plural forms of the texts of the catalog in place of the rules of the engine. Rules added for a language serve it and every language under it that has none of its own, so rules of `pt` serve `pt-BR`, and the rules added last answer first.
class PluralRulesClient final {
  public:
    static constexpr std::string_view kName = "haylen.localization.PluralRules";

    PluralRulesClient() = default;
    explicit PluralRulesClient(HaylenObject object) noexcept : table(static_cast<const HaylenLocalizationPluralRulesTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    [[nodiscard]] HaylenHandle add(std::string_view language, PluralRuleClient rule, HaylenOwner owner) const {
        HaylenHandle result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->add(self, haylen::core::ContractValues::toC(language), rule.getObject(), owner, &result, failure.getError());
        failure.check(code, kName, "add");
        return result;
    }

    void remove(HaylenHandle rule) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->remove(self, rule, failure.getError());
        failure.check(code, kName, "remove");
    }

  private:
    const HaylenLocalizationPluralRulesTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::localization
