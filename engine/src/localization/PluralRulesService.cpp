#include "localization/PluralRulesService.hpp"

#include <format>
#include <stdexcept>
#include <utility>

#include "core/kernel/LifetimesService.hpp"
#include "haylen/core/ContractError.hpp"
#include "haylen/localization/Catalog.hpp"

namespace haylen::localization {

HaylenHandle PluralRulesService::add(std::string_view language, PluralRuleClient rule, HaylenOwner owner) {
    if (!rule.isPresent()) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, std::format("The plural rules of \"{}\" need the object that implements them.", language));
    }

    Catalog::PluralRule rules{.select = [rule](double count) { return rule.select(count); }, .selectOrdinal = [rule](double count) { return rule.selectOrdinal(count); }};
    core::Connection connection;
    try {
        connection = catalog.addPluralRule(language, std::move(rules), lifetimes->toLifetime(owner));
    } catch (const std::invalid_argument& error) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, error.what());
    }

    std::erase_if(added, [](const auto& entry) { return !entry.second.isConnected(); });
    const HaylenHandle handle = next++;
    added.emplace(handle, std::move(connection));
    return handle;
}

void PluralRulesService::remove(HaylenHandle rule) {
    const auto found = added.find(rule);
    if (found == added.end() || !found->second.isConnected()) {
        throw core::ContractError(HAYLEN_RESULT_STALE, std::format("The plural rules {} were removed or their owner ended.", rule));
    }

    found->second.disconnect();
    added.erase(found);
}

} // namespace haylen::localization
