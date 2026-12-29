// The command "haylen engine contract" generates this file from `engine/contract/localization.json`, and the digest of the rest of the file is `d6522e3d0265e35289789ae53b5ea572f8057ddb37b5de53774711ae39f6f826`.
#pragma once

#include <cstdint>
#include <span>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractArguments.hpp"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/localization/CatalogSourceClient.hpp"
#include "haylen/localization/CatalogSourcesClient.hpp"

namespace haylen::localization {

// The base of an implementation of `haylen.localization.CatalogSources`, whose object fills the table of the contract with the functions of the class.
class CatalogSourcesProvider {
  public:
    virtual ~CatalogSourcesProvider() = default;

    CatalogSourcesProvider(const CatalogSourcesProvider&) = delete;
    CatalogSourcesProvider& operator=(const CatalogSourcesProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] CatalogSourcesClient getClient() noexcept {
        return CatalogSourcesClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static CatalogSourcesProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<CatalogSourcesProvider*>(object.self) : nullptr;
    }

    // Where the host writes the object that the provider stands in front of, once `PluginDefinition::wrap` wraps the service with it.
    [[nodiscard]] HaylenObject& getInnerObject() noexcept {
        return inner;
    }

    // The client of the object that the provider stands in front of, which also answers every function that may be left out and that the class does not override.
    [[nodiscard]] CatalogSourcesClient getInner() const noexcept {
        return CatalogSourcesClient(inner);
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    virtual HaylenHandle add(std::string_view name, CatalogSourceClient source, HaylenOwner owner) = 0;
    virtual void remove(HaylenHandle source) = 0;
    virtual void deliver(HaylenHandle source, std::string_view language, std::string_view texts) = 0;

  protected:
    CatalogSourcesProvider() = default;

  private:
    HaylenObject inner{};

    static HaylenResult addEntry(void* self, HaylenString name, HaylenObject source, HaylenOwner owner, HaylenHandle* result, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, CatalogSourcesClient::kName, "add", {}}, [&] {
            haylen::core::ContractArguments::requireWhole<CatalogSourceClient>(source, CatalogSourcesClient::kName, "add", "source");
            haylen::core::ContractArguments::requireOwner(owner, CatalogSourcesClient::kName, "add", "owner");
            *result = static_cast<CatalogSourcesProvider*>(self)->add(haylen::core::ContractValues::fromC(name), CatalogSourceClient(source), owner);
        });
        // clang-format on
    }

    static HaylenResult removeEntry(void* self, HaylenHandle source, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, CatalogSourcesClient::kName, "remove", {}}, [&] { static_cast<CatalogSourcesProvider*>(self)->remove(source); });
    }

    static HaylenResult deliverEntry(void* self, HaylenHandle source, HaylenString language, HaylenString texts, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, CatalogSourcesClient::kName, "deliver", {}}, [&] { static_cast<CatalogSourcesProvider*>(self)->deliver(source, haylen::core::ContractValues::fromC(language), haylen::core::ContractValues::fromC(texts)); });
    }

    [[nodiscard]] static const HaylenLocalizationCatalogSourcesTable& getTable() noexcept {
        static constexpr HaylenLocalizationCatalogSourcesTable table{.add = &CatalogSourcesProvider::addEntry, .remove = &CatalogSourcesProvider::removeEntry, .deliver = &CatalogSourcesProvider::deliverEntry};
        return table;
    }
};

} // namespace haylen::localization
