// The command "haylen engine contract" generates this file from `engine/contract/localization.json`, and the digest of the rest of the file is `51dd3cb011647b19ec595dea9a157db11336e490e03459f1b7280c8b29b048af`.
#pragma once

#include <array>
#include <cstdint>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenLocalization.h"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/EnumTable.hpp"

namespace haylen::localization {

// The client of the interface `haylen.localization.PluralRule`, which calls the table of its provider. The plural rules of a language that a plugin or a script adds, which pick the plural category of a count, such as the rules of a language that the engine has no rules for or of a language that a game invents for its world. The catalog asks the rules for every text of a plural form in their language.
class PluralRuleClient final {
  public:
    // A plural category of the Unicode plural rules, which names a form of a text.
    enum class Category : std::uint32_t {
        Zero,
        One,
        Two,
        Few,
        Many,
        Other,
    };

    static constexpr std::string_view kName = "haylen.localization.PluralRule";

    PluralRuleClient() = default;
    explicit PluralRuleClient(HaylenObject object) noexcept : table(static_cast<const HaylenLocalizationPluralRuleTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    [[nodiscard]] PluralRuleClient::Category select(double count) const {
        uint32_t result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->select(self, count, &result, failure.getError());
        failure.check(code, kName, "select");
        return static_cast<PluralRuleClient::Category>(result);
    }

    [[nodiscard]] PluralRuleClient::Category selectOrdinal(double count) const {
        uint32_t result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->selectOrdinal(self, count, &result, failure.getError());
        failure.check(code, kName, "selectOrdinal");
        return static_cast<PluralRuleClient::Category>(result);
    }

  private:
    const HaylenLocalizationPluralRuleTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::localization

namespace haylen::core {

template <> struct EnumNames<haylen::localization::PluralRuleClient::Category> : EnumTable<haylen::localization::PluralRuleClient::Category> {
    static constexpr std::array<Entry, 6> kNames{{{"zero", Value::Zero}, {"one", Value::One}, {"two", Value::Two}, {"few", Value::Few}, {"many", Value::Many}, {"other", Value::Other}}};
};

} // namespace haylen::core
