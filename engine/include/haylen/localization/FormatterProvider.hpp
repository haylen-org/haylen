// The command "haylen engine contract" generates this file from `engine/contract/localization.json`, and the digest of the rest of the file is `24822824cccceb7fb41f54b0bf144bfe2303f3bd6b86ab01efd368cf234382f6`.
#pragma once

#include <cstdint>
#include <span>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractChain.hpp"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/localization/FormatterClient.hpp"

namespace haylen::localization {

// The base of an implementation of `haylen.localization.Formatter`, whose object fills the table of the contract with the functions of the class.
class FormatterProvider {
  public:
    virtual ~FormatterProvider() = default;

    FormatterProvider(const FormatterProvider&) = delete;
    FormatterProvider& operator=(const FormatterProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] FormatterClient getClient() noexcept {
        return FormatterClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static FormatterProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<FormatterProvider*>(object.self) : nullptr;
    }

    // Where the host writes the object that the provider stands in front of, once `PluginDefinition::wrap` wraps the service with it.
    [[nodiscard]] HaylenObject& getInnerObject() noexcept {
        return inner;
    }

    // The client of the object that the provider stands in front of, which also answers every function that may be left out and that the class does not override.
    [[nodiscard]] FormatterClient getInner() const noexcept {
        return FormatterClient(inner);
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    [[nodiscard]] virtual std::string_view formatNumber(std::string_view language, double value, const FormatterClient::NumberOptions& options) = 0;
    [[nodiscard]] virtual std::string_view formatDate(std::string_view language, std::int64_t seconds, const FormatterClient::DateOptions& options) = 0;
    [[nodiscard]] virtual std::string_view formatList(std::string_view language, std::span<const HaylenString> items, FormatterClient::ListType type) = 0;
    [[nodiscard]] virtual FormatterClient::Calendar getCalendar(std::string_view language) = 0;
    [[nodiscard]] virtual std::string_view getMonthName(std::string_view language, std::int32_t month, FormatterClient::Width width) = 0;
    [[nodiscard]] virtual std::string_view getDayName(std::string_view language, FormatterClient::Weekday day, FormatterClient::Width width) = 0;
    [[nodiscard]] virtual std::string_view getDayPeriodName(std::string_view language, FormatterClient::DayPeriod period) = 0;

  protected:
    FormatterProvider() = default;

  private:
    HaylenObject inner{};

    static HaylenResult formatNumberEntry(void* self, HaylenString language, double value, const HaylenLocalizationFormatterNumberOptions* options, HaylenString* result, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, FormatterClient::kName, "formatNumber", {{options == nullptr ? nullptr : &options->header, HAYLEN_LOCALIZATION_FORMATTER_NUMBER_OPTIONS_TYPE, "haylen.localization.Formatter.NumberOptions"}}}, [&] {
            haylen::core::ContractChain::requireKnown(options->header.next, static_cast<FormatterProvider*>(self)->getKnownChains(), FormatterClient::kName, "formatNumber");
            *result = haylen::core::ContractValues::toC(static_cast<FormatterProvider*>(self)->formatNumber(haylen::core::ContractValues::fromC(language), value, FormatterClient::NumberOptions::fromC(*options)));
        });
        // clang-format on
    }

    static HaylenResult formatDateEntry(void* self, HaylenString language, int64_t seconds, const HaylenLocalizationFormatterDateOptions* options, HaylenString* result, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, FormatterClient::kName, "formatDate", {{options == nullptr ? nullptr : &options->header, HAYLEN_LOCALIZATION_FORMATTER_DATE_OPTIONS_TYPE, "haylen.localization.Formatter.DateOptions"}}}, [&] {
            haylen::core::ContractChain::requireKnown(options->header.next, static_cast<FormatterProvider*>(self)->getKnownChains(), FormatterClient::kName, "formatDate");
            *result = haylen::core::ContractValues::toC(static_cast<FormatterProvider*>(self)->formatDate(haylen::core::ContractValues::fromC(language), seconds, FormatterClient::DateOptions::fromC(*options)));
        });
        // clang-format on
    }

    static HaylenResult formatListEntry(void* self, HaylenString language, const HaylenString* items, size_t itemsCount, uint32_t type, HaylenString* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, FormatterClient::kName, "formatList", {}}, [&] { *result = haylen::core::ContractValues::toC(static_cast<FormatterProvider*>(self)->formatList(haylen::core::ContractValues::fromC(language), itemsCount == 0 ? std::span<const HaylenString>() : std::span<const HaylenString>(items, itemsCount), static_cast<FormatterClient::ListType>(type))); });
    }

    static HaylenResult getCalendarEntry(void* self, HaylenString language, HaylenLocalizationFormatterCalendar* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, FormatterClient::kName, "getCalendar", {}}, [&] { *result = FormatterClient::Calendar::toC(static_cast<FormatterProvider*>(self)->getCalendar(haylen::core::ContractValues::fromC(language))); });
    }

    static HaylenResult getMonthNameEntry(void* self, HaylenString language, int32_t month, uint32_t width, HaylenString* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, FormatterClient::kName, "getMonthName", {}}, [&] { *result = haylen::core::ContractValues::toC(static_cast<FormatterProvider*>(self)->getMonthName(haylen::core::ContractValues::fromC(language), month, static_cast<FormatterClient::Width>(width))); });
    }

    static HaylenResult getDayNameEntry(void* self, HaylenString language, uint32_t day, uint32_t width, HaylenString* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, FormatterClient::kName, "getDayName", {}}, [&] { *result = haylen::core::ContractValues::toC(static_cast<FormatterProvider*>(self)->getDayName(haylen::core::ContractValues::fromC(language), static_cast<FormatterClient::Weekday>(day), static_cast<FormatterClient::Width>(width))); });
    }

    static HaylenResult getDayPeriodNameEntry(void* self, HaylenString language, uint32_t period, HaylenString* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, FormatterClient::kName, "getDayPeriodName", {}}, [&] { *result = haylen::core::ContractValues::toC(static_cast<FormatterProvider*>(self)->getDayPeriodName(haylen::core::ContractValues::fromC(language), static_cast<FormatterClient::DayPeriod>(period))); });
    }

    [[nodiscard]] static const HaylenLocalizationFormatterTable& getTable() noexcept {
        static constexpr HaylenLocalizationFormatterTable table{.formatNumber = &FormatterProvider::formatNumberEntry, .formatDate = &FormatterProvider::formatDateEntry, .formatList = &FormatterProvider::formatListEntry, .getCalendar = &FormatterProvider::getCalendarEntry, .getMonthName = &FormatterProvider::getMonthNameEntry, .getDayName = &FormatterProvider::getDayNameEntry, .getDayPeriodName = &FormatterProvider::getDayPeriodNameEntry};
        return table;
    }
};

} // namespace haylen::localization
