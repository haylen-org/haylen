#include "localization/CatalogsService.hpp"

#include <cmath>
#include <cstdint>
#include <format>
#include <stdexcept>
#include <string>
#include <vector>

#include "core/VariantJson.hpp"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/Json.hpp"
#include "haylen/core/JsonReader.hpp"
#include "haylen/localization/LocalizationPlugin.hpp"
#include "haylen/text/Direction.hpp"

namespace haylen::localization {

std::string_view CatalogsService::getLanguage() noexcept {
    return catalog.getLanguage();
}

std::string_view CatalogsService::getFallback() noexcept {
    return catalog.getFallback();
}

void CatalogsService::setLanguage(std::string_view language) {
    try {
        catalog.setLanguage(language);
    } catch (const std::invalid_argument& error) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, error.what());
    }
}

void CatalogsService::followSystem() noexcept {
    catalog.followSystem();
}

bool CatalogsService::isFollowingSystem() noexcept {
    return catalog.isFollowingSystem();
}

void CatalogsService::setFallback(std::string_view language) {
    try {
        catalog.setFallback(language);
    } catch (const std::invalid_argument& error) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, error.what());
    }
}

HaylenHandle CatalogsService::addTexts(std::string_view language, const core::Variant& texts, HaylenOwner owner) {
    const core::Lifetime lifetime = owners->toLifetime(owner);
    try {
        const core::Json table = core::VariantJson::toJson(texts);
        return added.add(catalog.addTexts(std::string(language), core::JsonReader::fromTable(table, "localization.addTexts"), lifetime));
    } catch (const std::invalid_argument& error) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, error.what());
    }
}

void CatalogsService::removeTexts(HaylenHandle texts) {
    added.remove(texts, std::format("The texts {} of the catalog", texts));
}

std::uint32_t CatalogsService::getLanguageCount() noexcept {
    return static_cast<std::uint32_t>(catalog.getLanguages().size());
}

std::string_view CatalogsService::getLanguageAt(std::uint32_t index) {
    const std::vector<std::string>& languages = catalog.getLanguages();
    if (index >= languages.size()) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, std::format("The catalog has {} languages, so it has no language at the place {}.", languages.size(), index));
    }

    return languages[index];
}

std::string_view CatalogsService::findBestMatch(std::string_view tag) {
    try {
        text = catalog.findBestMatch(tag).value_or(std::string());
    } catch (const std::invalid_argument& error) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, error.what());
    }

    return text;
}

bool CatalogsService::isRightToLeft(std::string_view language) {
    try {
        return catalog.getDirection(language) == text::Direction::RightToLeft;
    } catch (const std::invalid_argument& error) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, error.what());
    }
}

PluralRuleClient::Category CatalogsService::selectPlural(std::string_view language, double count) {
    return catalog.selectPlural(readPluralLanguage(language, count), count);
}

PluralRuleClient::Category CatalogsService::selectOrdinal(std::string_view language, double count) {
    return catalog.selectOrdinal(readPluralLanguage(language, count), count);
}

std::string CatalogsService::readPluralLanguage(std::string_view language, double count) {
    if (!std::isfinite(count)) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, std::format("The plural category needs a finite count, not {}.", count));
    }

    try {
        return Catalog::normalizeTag(language);
    } catch (const std::invalid_argument& error) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, error.what());
    }
}

void CatalogsService::setPseudo(bool value) noexcept {
    catalog.setPseudo(value);
}

bool CatalogsService::isPseudo() noexcept {
    return catalog.isPseudo();
}

std::uint64_t CatalogsService::getRevision() noexcept {
    return catalog.getRevision();
}

bool CatalogsService::has(std::string_view key) noexcept {
    return catalog.has(key);
}

std::string_view CatalogsService::getText(std::string_view key, const core::Variant& arguments) {
    text.clear();
    try {
        catalog.appendText(text, key, arguments);
    } catch (const std::invalid_argument& error) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, error.what());
    }

    return text;
}

std::string_view CatalogsService::getAssetPath(std::string_view path) {
    core::ContractError::asInvalidResult([&] { text = plugin.getAssetPath(path); });
    return text;
}

} // namespace haylen::localization
