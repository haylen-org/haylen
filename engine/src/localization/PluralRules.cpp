#include "haylen/localization/PluralRules.hpp"

#include "localization/PluralRuleTable.hpp"

namespace haylen::localization {

PluralRuleClient::Category PluralRules::select(std::string_view language, double count) noexcept {
    return PluralRuleTable::getCardinal().select(language, count);
}

PluralRuleClient::Category PluralRules::selectOrdinal(std::string_view language, double count) noexcept {
    return PluralRuleTable::getOrdinal().select(language, count);
}

} // namespace haylen::localization
