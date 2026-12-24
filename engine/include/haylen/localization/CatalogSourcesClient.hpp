// The command "haylen engine contract" generates this file from `engine/contract/localization.json`, and the digest of the rest of the file is `1b3206a91ddbd60f2c6e0578ff194a3ff03d081307683388b75e97c43c415e08`.
#pragma once

#include <cstdint>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenLocalization.h"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/localization/CatalogSourceClient.hpp"

namespace haylen::localization {

// The client of the service `haylen.localization.CatalogSources`, which calls the table of its provider. The sources of texts that plugins add to the catalog, whose texts lie over the texts of the package while their owners last.
class CatalogSourcesClient final {
  public:
    static constexpr std::string_view kName = "haylen.localization.CatalogSources";

    CatalogSourcesClient() = default;
    explicit CatalogSourcesClient(HaylenObject object) noexcept : table(static_cast<const HaylenLocalizationCatalogSourcesTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    HaylenHandle add(std::string_view name, CatalogSourceClient source, HaylenOwner owner) const {
        HaylenHandle result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->add(self, haylen::core::ContractValues::toC(name), source.getObject(), owner, &result, failure.getError());
        failure.check(code, kName, "add");
        return result;
    }

    void remove(HaylenHandle source) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->remove(self, source, failure.getError());
        failure.check(code, kName, "remove");
    }

    void deliver(HaylenHandle source, std::string_view language, std::string_view texts) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->deliver(self, source, haylen::core::ContractValues::toC(language), haylen::core::ContractValues::toC(texts), failure.getError());
        failure.check(code, kName, "deliver");
    }

  private:
    const HaylenLocalizationCatalogSourcesTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::localization
