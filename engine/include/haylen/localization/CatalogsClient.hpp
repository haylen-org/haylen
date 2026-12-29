// The command "haylen engine contract" generates this file from `engine/contract/localization.json`, and the digest of the rest of the file is `bfe3e9e8c8e809d59c944ca513cd5fc7fba155db3c62c54f8ca4771cac57dfc7`.
#pragma once

#include <array>
#include <cstdint>
#include <span>
#include <string>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenLocalization.h"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/core/EventsClient.hpp"
#include "haylen/core/TypeAccessorsClient.hpp"
#include "haylen/core/TypeAccessorsProvider.hpp"
#include "haylen/core/TypesClient.hpp"
#include "haylen/core/Variant.hpp"
#include "haylen/localization/PluralRuleClient.hpp"

namespace haylen::localization {

// The client of the service `haylen.localization.Catalogs`, which calls the table of its provider. The catalog of one engine, whose texts the interface of the app and the scripts read in the current language. Keys missing from the current language come from the fallback language, and keys missing from both come back unchanged so the gap shows on screen.
class CatalogsClient final {
  public:
    // The current language changed, because the app picked one, the languages of the system changed, the fallback changed or the app added a language that matches better. It arrives at the start of the frame after the change.
    struct LanguageChanged {
        static constexpr std::uint64_t kType = HAYLEN_LOCALIZATION_CATALOGS_LANGUAGE_CHANGED_TYPE;
        static constexpr std::string_view kTypeName = "haylen.localization.Catalogs.LanguageChanged";

        std::string_view language{};
        std::string_view previous{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenLocalizationCatalogsLanguageChanged toC(const LanguageChanged& value) noexcept {
            HaylenLocalizationCatalogsLanguageChanged result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.language = haylen::core::ContractValues::toC(value.language);
            result.previous = haylen::core::ContractValues::toC(value.previous);
            return result;
        }
        [[nodiscard]] static LanguageChanged fromC(const HaylenLocalizationCatalogsLanguageChanged& value) noexcept {
            LanguageChanged result;
            result.language = haylen::core::ContractValues::fromC(value.language);
            result.previous = haylen::core::ContractValues::fromC(value.previous);
            result.next = value.header.next;
            return result;
        }

        // The name of the type of the event in the type registry, by which plugins hear it and scripts hear it with a lowercase first letter.
        static constexpr std::string_view kName = "LanguageChanged";

        // Reads the fields of the event for the type registry by their places, so the inspector, the listeners of every plugin and the scripts read it, while nothing writes it.
        class Accessors final : public haylen::core::TypeAccessorsProvider {
          public:
            [[nodiscard]] const haylen::core::Variant& read(HaylenInstance target, std::uint32_t property) override {
                const auto& event = *static_cast<const HaylenLocalizationCatalogsLanguageChanged*>(target.pointer);
                switch (property) {
                case 0:
                    value = haylen::core::Variant::fromString(std::string(haylen::core::ContractValues::fromC(event.language)));
                    break;
                case 1:
                    value = haylen::core::Variant::fromString(std::string(haylen::core::ContractValues::fromC(event.previous)));
                    break;
                default:
                    throw haylen::core::ContractError(HAYLEN_RESULT_INVALID, "The event \"LanguageChanged\" has no property at that place.");
                }
                return value;
            }
            void write(HaylenInstance, std::uint32_t, const haylen::core::Variant&) override {
                throw haylen::core::ContractError(HAYLEN_RESULT_INVALID, "The fields of the event \"LanguageChanged\" are read-only.");
            }
            [[nodiscard]] const haylen::core::Variant& invoke(HaylenInstance, std::uint32_t, std::span<const HaylenVariant>) override {
                throw haylen::core::ContractError(HAYLEN_RESULT_INVALID, "The event \"LanguageChanged\" has no methods.");
            }
            [[nodiscard]] bool isValid(HaylenInstance) noexcept override {
                return true;
            }

          private:
            haylen::core::Variant value;
        };

        // Registers the type of the event through `haylen.core.Types`, which its publisher does once in its start before it emits the event, and returns the id of the type, which `emit` and the listeners take.
        [[nodiscard]] static std::uint32_t addType(const haylen::core::TypesClient& types) {
            static const std::array<HaylenCoreTypesProperty, 2> properties{{
                haylen::core::TypesClient::Property::toC({.name = "language", .kind = haylen::core::TypesClient::Kind::String, .access = haylen::core::TypesClient::Access::ReadOnly}),
                haylen::core::TypesClient::Property::toC({.name = "previous", .kind = haylen::core::TypesClient::Kind::String, .access = haylen::core::TypesClient::Access::ReadOnly}),
            }};
            static Accessors& accessors = *new Accessors();
            return types.add({.name = kName, .category = haylen::core::TypesClient::Category::Event, .properties = properties, .methods = {}}, accessors.getClient());
        }

        // Publishes the event through `haylen.core.Events` as the type that `addType` returned, on a channel or on none for an empty text, and tells whether a listener consumed it.
        [[nodiscard]] static bool emit(const haylen::core::EventsClient& events, std::uint32_t type, const LanguageChanged& published, std::string_view channel) {
            HaylenLocalizationCatalogsLanguageChanged form = toC(published);
            return events.emit({.type = type, .pointer = &form}, channel);
        }
    };

    static constexpr std::string_view kName = "haylen.localization.Catalogs";

    CatalogsClient() = default;
    explicit CatalogsClient(HaylenObject object) noexcept : table(static_cast<const HaylenLocalizationCatalogsTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    [[nodiscard]] std::string_view getLanguage() const noexcept {
        return haylen::core::ContractValues::fromC(table->getLanguage(self));
    }

    [[nodiscard]] std::string_view getFallback() const noexcept {
        return haylen::core::ContractValues::fromC(table->getFallback(self));
    }

    void setLanguage(std::string_view language) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->setLanguage(self, haylen::core::ContractValues::toC(language), failure.getError());
        failure.check(code, kName, "setLanguage");
    }

    void followSystem() const noexcept {
        table->followSystem(self);
    }

    [[nodiscard]] bool isFollowingSystem() const noexcept {
        return table->isFollowingSystem(self);
    }

    void setFallback(std::string_view language) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->setFallback(self, haylen::core::ContractValues::toC(language), failure.getError());
        failure.check(code, kName, "setFallback");
    }

    HaylenHandle addTexts(std::string_view language, const haylen::core::Variant& texts, HaylenOwner owner) const {
        HaylenHandle result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->addTexts(self, haylen::core::ContractValues::toC(language), haylen::core::ContractValues::toC(texts), owner, &result, failure.getError());
        failure.check(code, kName, "addTexts");
        return result;
    }

    void removeTexts(HaylenHandle texts) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->removeTexts(self, texts, failure.getError());
        failure.check(code, kName, "removeTexts");
    }

    [[nodiscard]] std::uint32_t getLanguageCount() const noexcept {
        return table->getLanguageCount(self);
    }

    [[nodiscard]] std::string_view getLanguageAt(std::uint32_t index) const {
        HaylenString result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->getLanguageAt(self, index, &result, failure.getError());
        failure.check(code, kName, "getLanguageAt");
        return haylen::core::ContractValues::fromC(result);
    }

    [[nodiscard]] std::string_view findBestMatch(std::string_view tag) const {
        HaylenString result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->findBestMatch(self, haylen::core::ContractValues::toC(tag), &result, failure.getError());
        failure.check(code, kName, "findBestMatch");
        return haylen::core::ContractValues::fromC(result);
    }

    [[nodiscard]] bool isRightToLeft(std::string_view language) const {
        bool result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->isRightToLeft(self, haylen::core::ContractValues::toC(language), &result, failure.getError());
        failure.check(code, kName, "isRightToLeft");
        return result;
    }

    [[nodiscard]] PluralRuleClient::Category selectPlural(std::string_view language, double count) const {
        uint32_t result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->selectPlural(self, haylen::core::ContractValues::toC(language), count, &result, failure.getError());
        failure.check(code, kName, "selectPlural");
        return static_cast<PluralRuleClient::Category>(result);
    }

    [[nodiscard]] PluralRuleClient::Category selectOrdinal(std::string_view language, double count) const {
        uint32_t result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->selectOrdinal(self, haylen::core::ContractValues::toC(language), count, &result, failure.getError());
        failure.check(code, kName, "selectOrdinal");
        return static_cast<PluralRuleClient::Category>(result);
    }

    void setPseudo(bool value) const noexcept {
        table->setPseudo(self, value);
    }

    [[nodiscard]] bool isPseudo() const noexcept {
        return table->isPseudo(self);
    }

    [[nodiscard]] std::uint64_t getRevision() const noexcept {
        return table->getRevision(self);
    }

    [[nodiscard]] bool has(std::string_view key) const noexcept {
        return table->has(self, haylen::core::ContractValues::toC(key));
    }

    [[nodiscard]] std::string_view getText(std::string_view key, const haylen::core::Variant& arguments) const {
        HaylenString result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->getText(self, haylen::core::ContractValues::toC(key), haylen::core::ContractValues::toC(arguments), &result, failure.getError());
        failure.check(code, kName, "getText");
        return haylen::core::ContractValues::fromC(result);
    }

    [[nodiscard]] std::string_view getAssetPath(std::string_view path) const {
        HaylenString result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->getAssetPath(self, haylen::core::ContractValues::toC(path), &result, failure.getError());
        failure.check(code, kName, "getAssetPath");
        return haylen::core::ContractValues::fromC(result);
    }

  private:
    const HaylenLocalizationCatalogsTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::localization
