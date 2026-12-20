// The command "haylen engine contract" generates this file from `engine/contract/localization.json`, and the digest of the rest of the file is `3f668cb6f8246b68f21ea094346e6e567ccbd94c0d323f50742f800e04127f79`.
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

    void load(std::string_view language) const {
        core::ContractGuard::Collector failure;
        const HaylenResult code = table->load(self, core::ContractValues::toC(language), failure.getError());
        failure.check(code, kName, "load");
    }

  private:
    const HaylenLocalizationCatalogSourceTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::localization
