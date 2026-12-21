// The command "haylen engine contract" generates this file from `engine/contract/localization.json`, and the digest of the rest of the file is `f71f7db9525e99f0a40162cb83aa1426c121bfcba77352b0b1b72382645a6a38`.
#pragma once

#include <cstdint>
#include <span>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/localization/CatalogSourceClient.hpp"

namespace haylen::localization {

// The base of an implementation of `haylen.localization.CatalogSource`, whose object fills the table of the contract with the functions of the class.
class CatalogSourceProvider {
  public:
    virtual ~CatalogSourceProvider() = default;

    CatalogSourceProvider(const CatalogSourceProvider&) = delete;
    CatalogSourceProvider& operator=(const CatalogSourceProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] CatalogSourceClient getClient() noexcept {
        return CatalogSourceClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static CatalogSourceProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<CatalogSourceProvider*>(object.self) : nullptr;
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    virtual void load(std::string_view language) = 0;

  protected:
    CatalogSourceProvider() = default;

  private:
    static HaylenResult loadEntry(void* self, HaylenString language, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, CatalogSourceClient::kName, "load", {}}, [&] { static_cast<CatalogSourceProvider*>(self)->load(haylen::core::ContractValues::fromC(language)); });
    }

    [[nodiscard]] static const HaylenLocalizationCatalogSourceTable& getTable() noexcept {
        static constexpr HaylenLocalizationCatalogSourceTable table{.load = &CatalogSourceProvider::loadEntry};
        return table;
    }
};

} // namespace haylen::localization
