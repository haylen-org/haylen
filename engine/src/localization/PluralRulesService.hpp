#pragma once

#include <map>
#include <optional>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/Connection.hpp"
#include "haylen/core/Owners.hpp"
#include "haylen/localization/PluralRuleClient.hpp"
#include "haylen/localization/PluralRulesProvider.hpp"

namespace haylen::localization {
class Catalog;
}

namespace haylen::localization {

// The provider of `haylen.localization.PluralRules`, which adds the plural rules of plugins and scripts to the catalog of the localization plugin, until they are removed or their owners end.
class PluralRulesService final : public PluralRulesProvider {
  public:
    explicit PluralRulesService(Catalog& texts) noexcept : catalog(texts) {}

    // Takes the owners of the kernel, which turn the owners of the contract into the owners of the rules, once the engine starts the plugin.
    void start(const core::Owners& value) noexcept {
        owners = value;
    }

    HaylenHandle add(std::string_view language, PluralRuleClient rule, HaylenOwner owner) override;
    void remove(HaylenHandle rule) override;

  private:
    Catalog& catalog;
    std::optional<core::Owners> owners;
    std::map<HaylenHandle, core::Connection> added;
    HaylenHandle next = 1;
};

} // namespace haylen::localization
