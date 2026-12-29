// The command "haylen engine contract" generates this file from `engine/contract/localization.json`, and the digest of the rest of the file is `8f02a78e91ab67ef81e4520e6233d6f62b012e416ea3c9ab57dfe5ccef708321`.
#pragma once

#include <cstdint>
#include <span>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractArguments.hpp"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/core/Variant.hpp"
#include "haylen/localization/CatalogsClient.hpp"
#include "haylen/localization/PluralRuleClient.hpp"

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

    // Where the host writes the object that the provider stands in front of, once `PluginDefinition::wrap` wraps the service with it.
    [[nodiscard]] HaylenObject& getInnerObject() noexcept {
        return inner;
    }

    // The client of the object that the provider stands in front of, which also answers every function that may be left out and that the class does not override.
    [[nodiscard]] CatalogsClient getInner() const noexcept {
        return CatalogsClient(inner);
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    [[nodiscard]] virtual std::string_view getLanguage() noexcept = 0;
    [[nodiscard]] virtual std::string_view getFallback() noexcept = 0;
    virtual void setLanguage(std::string_view language) = 0;
    virtual void followSystem() noexcept = 0;
    [[nodiscard]] virtual bool isFollowingSystem() noexcept = 0;
    virtual void setFallback(std::string_view language) = 0;
    virtual HaylenHandle addTexts(std::string_view language, const haylen::core::Variant& texts, HaylenOwner owner) = 0;
    virtual void removeTexts(HaylenHandle texts) = 0;
    [[nodiscard]] virtual std::uint32_t getLanguageCount() noexcept = 0;
    [[nodiscard]] virtual std::string_view getLanguageAt(std::uint32_t index) = 0;
    [[nodiscard]] virtual std::string_view findBestMatch(std::string_view tag) = 0;
    [[nodiscard]] virtual bool isRightToLeft(std::string_view language) = 0;
    [[nodiscard]] virtual PluralRuleClient::Category selectPlural(std::string_view language, double count) = 0;
    [[nodiscard]] virtual PluralRuleClient::Category selectOrdinal(std::string_view language, double count) = 0;
    virtual void setPseudo(bool value) noexcept = 0;
    [[nodiscard]] virtual bool isPseudo() noexcept = 0;
    [[nodiscard]] virtual std::uint64_t getRevision() noexcept = 0;
    [[nodiscard]] virtual bool has(std::string_view key) noexcept = 0;
    [[nodiscard]] virtual std::string_view getText(std::string_view key, const haylen::core::Variant& arguments) = 0;
    [[nodiscard]] virtual std::string_view getAssetPath(std::string_view path) = 0;

  protected:
    CatalogsProvider() = default;

  private:
    HaylenObject inner{};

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

    static bool isFollowingSystemEntry(void* self) noexcept {
        return haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, CatalogsClient::kName, "isFollowingSystem", {}}, [&]() noexcept { return static_cast<CatalogsProvider*>(self)->isFollowingSystem(); });
    }

    static HaylenResult setFallbackEntry(void* self, HaylenString language, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, CatalogsClient::kName, "setFallback", {}}, [&] { static_cast<CatalogsProvider*>(self)->setFallback(haylen::core::ContractValues::fromC(language)); });
    }

    static HaylenResult addTextsEntry(void* self, HaylenString language, HaylenVariant texts, HaylenOwner owner, HaylenHandle* result, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, CatalogsClient::kName, "addTexts", {}}, [&] {
            haylen::core::ContractArguments::requireOwner(owner, CatalogsClient::kName, "addTexts", "owner");
            *result = static_cast<CatalogsProvider*>(self)->addTexts(haylen::core::ContractValues::fromC(language), haylen::core::ContractValues::fromC(texts), owner);
        });
        // clang-format on
    }

    static HaylenResult removeTextsEntry(void* self, HaylenHandle texts, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, CatalogsClient::kName, "removeTexts", {}}, [&] { static_cast<CatalogsProvider*>(self)->removeTexts(texts); });
    }

    static uint32_t getLanguageCountEntry(void* self) noexcept {
        return haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, CatalogsClient::kName, "getLanguageCount", {}}, [&]() noexcept { return static_cast<CatalogsProvider*>(self)->getLanguageCount(); });
    }

    static HaylenResult getLanguageAtEntry(void* self, uint32_t index, HaylenString* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, CatalogsClient::kName, "getLanguageAt", {}}, [&] { *result = haylen::core::ContractValues::toC(static_cast<CatalogsProvider*>(self)->getLanguageAt(index)); });
    }

    static HaylenResult findBestMatchEntry(void* self, HaylenString tag, HaylenString* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, CatalogsClient::kName, "findBestMatch", {}}, [&] { *result = haylen::core::ContractValues::toC(static_cast<CatalogsProvider*>(self)->findBestMatch(haylen::core::ContractValues::fromC(tag))); });
    }

    static HaylenResult isRightToLeftEntry(void* self, HaylenString language, bool* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, CatalogsClient::kName, "isRightToLeft", {}}, [&] { *result = static_cast<CatalogsProvider*>(self)->isRightToLeft(haylen::core::ContractValues::fromC(language)); });
    }

    static HaylenResult selectPluralEntry(void* self, HaylenString language, double count, uint32_t* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, CatalogsClient::kName, "selectPlural", {}}, [&] { *result = static_cast<std::uint32_t>(static_cast<CatalogsProvider*>(self)->selectPlural(haylen::core::ContractValues::fromC(language), count)); });
    }

    static HaylenResult selectOrdinalEntry(void* self, HaylenString language, double count, uint32_t* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, CatalogsClient::kName, "selectOrdinal", {}}, [&] { *result = static_cast<std::uint32_t>(static_cast<CatalogsProvider*>(self)->selectOrdinal(haylen::core::ContractValues::fromC(language), count)); });
    }

    static void setPseudoEntry(void* self, bool value) noexcept {
        haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, CatalogsClient::kName, "setPseudo", {}}, [&]() noexcept { static_cast<CatalogsProvider*>(self)->setPseudo(value); });
    }

    static bool isPseudoEntry(void* self) noexcept {
        return haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, CatalogsClient::kName, "isPseudo", {}}, [&]() noexcept { return static_cast<CatalogsProvider*>(self)->isPseudo(); });
    }

    static uint64_t getRevisionEntry(void* self) noexcept {
        return haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, CatalogsClient::kName, "getRevision", {}}, [&]() noexcept { return static_cast<CatalogsProvider*>(self)->getRevision(); });
    }

    static bool hasEntry(void* self, HaylenString key) noexcept {
        return haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, CatalogsClient::kName, "has", {}}, [&]() noexcept { return static_cast<CatalogsProvider*>(self)->has(haylen::core::ContractValues::fromC(key)); });
    }

    static HaylenResult getTextEntry(void* self, HaylenString key, HaylenVariant arguments, HaylenString* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, CatalogsClient::kName, "getText", {}}, [&] { *result = haylen::core::ContractValues::toC(static_cast<CatalogsProvider*>(self)->getText(haylen::core::ContractValues::fromC(key), haylen::core::ContractValues::fromC(arguments))); });
    }

    static HaylenResult getAssetPathEntry(void* self, HaylenString path, HaylenString* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, CatalogsClient::kName, "getAssetPath", {}}, [&] { *result = haylen::core::ContractValues::toC(static_cast<CatalogsProvider*>(self)->getAssetPath(haylen::core::ContractValues::fromC(path))); });
    }

    [[nodiscard]] static const HaylenLocalizationCatalogsTable& getTable() noexcept {
        static constexpr HaylenLocalizationCatalogsTable table{.getLanguage = &CatalogsProvider::getLanguageEntry, .getFallback = &CatalogsProvider::getFallbackEntry, .setLanguage = &CatalogsProvider::setLanguageEntry, .followSystem = &CatalogsProvider::followSystemEntry, .isFollowingSystem = &CatalogsProvider::isFollowingSystemEntry, .setFallback = &CatalogsProvider::setFallbackEntry, .addTexts = &CatalogsProvider::addTextsEntry, .removeTexts = &CatalogsProvider::removeTextsEntry, .getLanguageCount = &CatalogsProvider::getLanguageCountEntry, .getLanguageAt = &CatalogsProvider::getLanguageAtEntry, .findBestMatch = &CatalogsProvider::findBestMatchEntry, .isRightToLeft = &CatalogsProvider::isRightToLeftEntry, .selectPlural = &CatalogsProvider::selectPluralEntry, .selectOrdinal = &CatalogsProvider::selectOrdinalEntry, .setPseudo = &CatalogsProvider::setPseudoEntry, .isPseudo = &CatalogsProvider::isPseudoEntry, .getRevision = &CatalogsProvider::getRevisionEntry, .has = &CatalogsProvider::hasEntry, .getText = &CatalogsProvider::getTextEntry, .getAssetPath = &CatalogsProvider::getAssetPathEntry};
        return table;
    }
};

} // namespace haylen::localization
