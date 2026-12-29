#pragma once

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>

#include "core/ConnectionHandles.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/Owners.hpp"
#include "haylen/core/Variant.hpp"
#include "haylen/localization/Catalog.hpp"
#include "haylen/localization/CatalogsProvider.hpp"

namespace haylen::localization {

class LocalizationPlugin;

// The provider of `haylen.localization.Catalogs`, which answers from the catalog of the localization plugin.
class CatalogsService final : public CatalogsProvider {
  public:
    CatalogsService(const LocalizationPlugin& owner, Catalog& texts) noexcept : plugin(owner), catalog(texts) {}

    // Takes the owners of the kernel, which turn the owners of the contract into the owners of the texts, once the engine starts the plugin.
    void start(const core::Owners& value) noexcept {
        owners = value;
    }

    [[nodiscard]] std::string_view getLanguage() noexcept override;
    [[nodiscard]] std::string_view getFallback() noexcept override;
    void setLanguage(std::string_view language) override;
    void followSystem() noexcept override;
    [[nodiscard]] bool isFollowingSystem() noexcept override;
    void setFallback(std::string_view language) override;
    HaylenHandle addTexts(std::string_view language, const core::Variant& texts, HaylenOwner owner) override;
    void removeTexts(HaylenHandle texts) override;
    [[nodiscard]] std::uint32_t getLanguageCount() noexcept override;
    [[nodiscard]] std::string_view getLanguageAt(std::uint32_t index) override;
    [[nodiscard]] std::string_view findBestMatch(std::string_view tag) override;
    [[nodiscard]] bool isRightToLeft(std::string_view language) override;
    [[nodiscard]] PluralRuleClient::Category selectPlural(std::string_view language, double count) override;
    [[nodiscard]] PluralRuleClient::Category selectOrdinal(std::string_view language, double count) override;
    void setPseudo(bool value) noexcept override;
    [[nodiscard]] bool isPseudo() noexcept override;
    [[nodiscard]] std::uint64_t getRevision() noexcept override;
    [[nodiscard]] bool has(std::string_view key) noexcept override;
    [[nodiscard]] std::string_view getText(std::string_view key, const core::Variant& arguments) override;
    [[nodiscard]] std::string_view getAssetPath(std::string_view path) override;

  private:
    // Returns the canonical form of the language of a plural category, after it checked the count.
    [[nodiscard]] static std::string readPluralLanguage(std::string_view language, double count);

    const LocalizationPlugin& plugin;
    Catalog& catalog;
    std::optional<core::Owners> owners;
    core::ConnectionHandles added;

    // The text of the last call of `getText`, `getAssetPath` or `findBestMatch`, which the caller reads until its next call.
    std::string text;
};

} // namespace haylen::localization
