// The command "haylen engine contract" generates this file from `engine/contract/localization.json`, and the digest of the rest of the file is `a29d62bb4c3f94cb26f5f665615a5134badb31b97d6e43565c93e131bb721c9d`.
#pragma once

#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenLocalization.h"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"

namespace haylen::localization {

// The client of the interface `haylen.localization.CatalogSource`, which calls the table of its provider. A source of texts that a plugin adds to the catalog, such as one that downloads the texts of each language from a server. The texts of a source lie over the texts of the package, key by key, and the texts of a source added later lie over those of a source added before it.
class CatalogSourceClient final {
  public:
    static constexpr std::string_view kName = "haylen.localization.CatalogSource";

    CatalogSourceClient() = default;
    explicit CatalogSourceClient(HaylenObject object) noexcept : table(static_cast<const HaylenLocalizationCatalogSourceTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    // What the table of the object needs and does not give, as a sentence names it, or an empty text for a table that is whole.
    [[nodiscard]] std::string_view findMissing() const noexcept {
        if (table->load == nullptr) {
            return "the function \"load\"";
        }
        return {};
    }

    void load(std::string_view language) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->load(self, haylen::core::ContractValues::toC(language), failure.getError());
        failure.check(code, kName, "load");
    }

  private:
    const HaylenLocalizationCatalogSourceTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::localization
