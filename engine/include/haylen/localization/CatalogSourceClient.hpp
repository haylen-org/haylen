// The command "haylen engine contract" generates this file from `engine/contract/localization.json`, and the digest of the rest of the file is `a0eb15c605e994e65c69d6f36b7e3dbcf920220405376658232cc3cb15b57d34`.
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
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->load(self, haylen::core::ContractValues::toC(language), failure.getError());
        failure.check(code, kName, "load");
    }

  private:
    const HaylenLocalizationCatalogSourceTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::localization
