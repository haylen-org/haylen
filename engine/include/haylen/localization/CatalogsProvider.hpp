// The command "haylen engine contract" generates this file from `engine/contract/localization.json`, and the digest of the rest of the file is `0d610825b8b5786b09e2f183c64a181aef61e8cd8405659578cafb1b11357eaa`.
#pragma once

#include <cstdint>
#include <span>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/core/Variant.hpp"
#include "haylen/localization/CatalogsClient.hpp"

namespace haylen::localization {

// The base of an implementation of `haylen.localization.Catalogs`, whose object fills the table of the contract with the functions of the class.
class CatalogsProvider {
  public:
    virtual ~CatalogsProvider() = default;

    CatalogsProvider(const CatalogsProvider&) = delete;
    CatalogsProvider& operator=(const CatalogsProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] CatalogsClient getClient() noexcept {
        return CatalogsClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static CatalogsProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<CatalogsProvider*>(object.self) : nullptr;
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    [[nodiscard]] virtual std::string_view getLanguage() noexcept = 0;
    [[nodiscard]] virtual std::string_view getFallback() noexcept = 0;
    virtual void setLanguage(std::string_view language) = 0;
    virtual void followSystem() noexcept = 0;
    [[nodiscard]] virtual bool has(std::string_view key) noexcept = 0;
    [[nodiscard]] virtual std::string_view getText(std::string_view key, const haylen::core::Variant& arguments) = 0;

  protected:
    CatalogsProvider() = default;

  private:
    static HaylenString getLanguageEntry(void* self) noexcept {
        return haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, CatalogsClient::kName, "getLanguage", {}}, [&]() noexcept { return haylen::core::ContractValues::toC(static_cast<CatalogsProvider*>(self)->getLanguage()); });
    }

    static HaylenString getFallbackEntry(void* self) noexcept {
        return haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, CatalogsClient::kName, "getFallback", {}}, [&]() noexcept { return haylen::core::ContractValues::toC(static_cast<CatalogsProvider*>(self)->getFallback()); });
    }

    static HaylenResult setLanguageEntry(void* self, HaylenString language, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, CatalogsClient::kName, "setLanguage", {}}, [&] { static_cast<CatalogsProvider*>(self)->setLanguage(haylen::core::ContractValues::fromC(language)); });
    }

    static void followSystemEntry(void* self) noexcept {
        haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, CatalogsClient::kName, "followSystem", {}}, [&]() noexcept { static_cast<CatalogsProvider*>(self)->followSystem(); });
    }

    static bool hasEntry(void* self, HaylenString key) noexcept {
        return haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, CatalogsClient::kName, "has", {}}, [&]() noexcept { return static_cast<CatalogsProvider*>(self)->has(haylen::core::ContractValues::fromC(key)); });
    }

    static HaylenResult getTextEntry(void* self, HaylenString key, HaylenVariant arguments, HaylenString* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, CatalogsClient::kName, "getText", {}}, [&] { *result = haylen::core::ContractValues::toC(static_cast<CatalogsProvider*>(self)->getText(haylen::core::ContractValues::fromC(key), haylen::core::ContractValues::fromC(arguments))); });
    }

    [[nodiscard]] static const HaylenLocalizationCatalogsTable& getTable() noexcept {
        static constexpr HaylenLocalizationCatalogsTable table{.getLanguage = &CatalogsProvider::getLanguageEntry, .getFallback = &CatalogsProvider::getFallbackEntry, .setLanguage = &CatalogsProvider::setLanguageEntry, .followSystem = &CatalogsProvider::followSystemEntry, .has = &CatalogsProvider::hasEntry, .getText = &CatalogsProvider::getTextEntry};
        return table;
    }
};

} // namespace haylen::localization
