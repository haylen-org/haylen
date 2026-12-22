#pragma once

#include <map>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/Connection.hpp"
#include "haylen/localization/PluralRuleClient.hpp"
#include "haylen/localization/PluralRulesProvider.hpp"

namespace haylen::core {
class LifetimesService;
}

namespace haylen::localization {
class Catalog;
}

namespace haylen::localization {

// The provider of `haylen.localization.PluralRules`, which adds the plural rules of plugins and scripts to the catalog of the localization plugin, until they are removed or their owners end.
class PluralRulesService final : public PluralRulesProvider {
  public:
    explicit PluralRulesService(Catalog& texts) noexcept : catalog(texts) {}

    // Takes the owners of the kernel, which turn the owners of the contract into the owners of the rules, once the engine starts the plugin.
    void start(core::LifetimesService& owners) noexcept {
        lifetimes = &owners;
    }

    [[nodiscard]] HaylenHandle add(std::string_view language, PluralRuleClient rule, HaylenOwner owner) override;
    void remove(HaylenHandle rule) override;

  private:
    Catalog& catalog;
    core::LifetimesService* lifetimes = nullptr;
    std::map<HaylenHandle, core::Connection> added;
    HaylenHandle next = 1;
};

} // namespace haylen::localization
