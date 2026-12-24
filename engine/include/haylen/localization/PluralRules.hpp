#pragma once

#include <string_view>

#include "haylen/localization/PluralRuleClient.hpp"

namespace haylen::localization {

// Picks the plural category of a count by the rules that the CLDR gives a language, the categories of the Unicode plural rules: `zero`, `one`, `two`, `few`, `many` and `other`. Cardinal rules count things, as in "3 apples", and ordinal rules rank them, as in "3rd". A tag without rules of its own takes those of its tag without the last subtag, so `pt-BR` takes the rules of `pt`, and a language without rules uses `other` for every count. The language is a tag in the canonical form that `Catalog::normalizeTag` returns.
class PluralRules final {
  public:
    [[nodiscard]] static PluralRuleClient::Category select(std::string_view language, double count) noexcept;
    [[nodiscard]] static PluralRuleClient::Category selectOrdinal(std::string_view language, double count) noexcept;
};

} // namespace haylen::localization
