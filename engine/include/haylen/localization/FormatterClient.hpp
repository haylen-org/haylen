// The command "haylen engine contract" generates this file from `engine/contract/localization.json`, and the digest of the rest of the file is `f6fe6b480f451f9127e097e0b5bd1175d14844c4aa680e445c3b5c0f8221ae26`.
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
#include "haylen/core/EnumTable.hpp"

namespace haylen::localization {

// The client of the service `haylen.localization.Formatter`, which calls the table of its provider. The formatter of numbers, dates and lists in a language, with the names and the facts of its calendar, which the runtime of each platform provides from the formatters of its system, so every language that the system knows is written as the system writes it. A plugin of the engine that provides the service replaces the formatter of the platform for that engine. A language that the formatter does not know takes the forms of its base language, or of the root language of the formatter.
class FormatterClient final {
  public:
    // How a number is written.
    enum class NumberStyle : std::uint32_t {
        Decimal,
        Percent,
        Currency,
        Compact,
    };

    // Which parts of a moment are written.
    enum class DateParts : std::uint32_t {
        Date,
        Time,
        DateAndTime,
    };

    // How a date is written.
    enum class DateStyle : std::uint32_t {
        Short,
        Medium,
        Long,
        Full,
        Month,
    };

    // The time zone that a moment is written in.
    enum class TimeZone : std::uint32_t {
        Device,
        Offset,
    };

    // How the items of a list join.
    enum class ListType : std::uint32_t {
        And,
        Or,
    };

    // A day of the week.
    enum class Weekday : std::uint32_t {
        Sunday,
        Monday,
        Tuesday,
        Wednesday,
        Thursday,
        Friday,
        Saturday,
    };

    // How long a name is.
    enum class Width : std::uint32_t {
        Short,
        Long,
    };

    // How the clock of a language counts the hours.
    enum class HourCycle : std::uint32_t {
        H12,
        H23,
    };

    // A half of the day on a clock of twelve hours.
    enum class DayPeriod : std::uint32_t {
        Am,
        Pm,
    };

    // How `formatNumber` writes a number.
    struct NumberOptions {
        static constexpr std::uint64_t kType = HAYLEN_LOCALIZATION_FORMATTER_NUMBER_OPTIONS_TYPE;
        static constexpr std::string_view kTypeName = "haylen.localization.Formatter.NumberOptions";

        FormatterClient::NumberStyle style{};
        bool hasMinimumFractionDigits{};
        std::uint32_t minimumFractionDigits{};
        bool hasMaximumFractionDigits{};
        std::uint32_t maximumFractionDigits{};
        std::string_view currency{};
        bool grouping{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenLocalizationFormatterNumberOptions toC(const NumberOptions& value) noexcept {
            HaylenLocalizationFormatterNumberOptions result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.style = static_cast<std::uint32_t>(value.style);
            result.hasMinimumFractionDigits = value.hasMinimumFractionDigits;
            result.minimumFractionDigits = value.minimumFractionDigits;
            result.hasMaximumFractionDigits = value.hasMaximumFractionDigits;
            result.maximumFractionDigits = value.maximumFractionDigits;
            result.currency = haylen::core::ContractValues::toC(value.currency);
            result.grouping = value.grouping;
            return result;
        }
        [[nodiscard]] static NumberOptions fromC(const HaylenLocalizationFormatterNumberOptions& value) noexcept {
            NumberOptions result;
            result.style = static_cast<FormatterClient::NumberStyle>(value.style);
            result.hasMinimumFractionDigits = value.hasMinimumFractionDigits;
            result.minimumFractionDigits = value.minimumFractionDigits;
            result.hasMaximumFractionDigits = value.hasMaximumFractionDigits;
            result.maximumFractionDigits = value.maximumFractionDigits;
            result.currency = haylen::core::ContractValues::fromC(value.currency);
            result.grouping = value.grouping;
            result.next = value.header.next;
            return result;
        }
    };

    // How `formatDate` writes a moment.
    struct DateOptions {
        static constexpr std::uint64_t kType = HAYLEN_LOCALIZATION_FORMATTER_DATE_OPTIONS_TYPE;
        static constexpr std::string_view kTypeName = "haylen.localization.Formatter.DateOptions";

        FormatterClient::DateParts parts{};
        FormatterClient::DateStyle date{};
        FormatterClient::TimeZone timeZone{};
        std::int32_t offsetMinutes{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenLocalizationFormatterDateOptions toC(const DateOptions& value) noexcept {
            HaylenLocalizationFormatterDateOptions result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.parts = static_cast<std::uint32_t>(value.parts);
            result.date = static_cast<std::uint32_t>(value.date);
            result.timeZone = static_cast<std::uint32_t>(value.timeZone);
            result.offsetMinutes = value.offsetMinutes;
            return result;
        }
        [[nodiscard]] static DateOptions fromC(const HaylenLocalizationFormatterDateOptions& value) noexcept {
            DateOptions result;
            result.parts = static_cast<FormatterClient::DateParts>(value.parts);
            result.date = static_cast<FormatterClient::DateStyle>(value.date);
            result.timeZone = static_cast<FormatterClient::TimeZone>(value.timeZone);
            result.offsetMinutes = value.offsetMinutes;
            result.next = value.header.next;
            return result;
        }
    };

    // The facts of the Gregorian calendar of a language.
    struct Calendar {
        static constexpr std::uint64_t kType = HAYLEN_LOCALIZATION_FORMATTER_CALENDAR_TYPE;
        static constexpr std::string_view kTypeName = "haylen.localization.Formatter.Calendar";

        FormatterClient::Weekday firstDay{};
        FormatterClient::HourCycle hourCycle{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenLocalizationFormatterCalendar toC(const Calendar& value) noexcept {
            HaylenLocalizationFormatterCalendar result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.firstDay = static_cast<std::uint32_t>(value.firstDay);
            result.hourCycle = static_cast<std::uint32_t>(value.hourCycle);
            return result;
        }
        [[nodiscard]] static Calendar fromC(const HaylenLocalizationFormatterCalendar& value) noexcept {
            Calendar result;
            result.firstDay = static_cast<FormatterClient::Weekday>(value.firstDay);
            result.hourCycle = static_cast<FormatterClient::HourCycle>(value.hourCycle);
            result.next = value.header.next;
            return result;
        }
    };

    static constexpr std::string_view kName = "haylen.localization.Formatter";
    static constexpr std::string_view kAbsent = "This platform has no formatter of numbers, dates and lists, so the app adds a plugin that provides one.";

    FormatterClient() = default;
    explicit FormatterClient(HaylenObject object) noexcept : table(static_cast<const HaylenLocalizationFormatterTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    [[nodiscard]] std::string_view formatNumber(std::string_view language, double value, const FormatterClient::NumberOptions& options) const {
        if (table == nullptr) {
            throw haylen::core::ContractError(HAYLEN_RESULT_UNSUPPORTED, std::string(kAbsent));
        }
        const HaylenLocalizationFormatterNumberOptions optionsValue = FormatterClient::NumberOptions::toC(options);
        HaylenString result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->formatNumber(self, haylen::core::ContractValues::toC(language), value, &optionsValue, &result, failure.getError());
        failure.check(code, kName, "formatNumber");
        return haylen::core::ContractValues::fromC(result);
    }

    [[nodiscard]] std::string_view formatDate(std::string_view language, std::int64_t seconds, const FormatterClient::DateOptions& options) const {
        if (table == nullptr) {
            throw haylen::core::ContractError(HAYLEN_RESULT_UNSUPPORTED, std::string(kAbsent));
        }
        const HaylenLocalizationFormatterDateOptions optionsValue = FormatterClient::DateOptions::toC(options);
        HaylenString result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->formatDate(self, haylen::core::ContractValues::toC(language), seconds, &optionsValue, &result, failure.getError());
        failure.check(code, kName, "formatDate");
        return haylen::core::ContractValues::fromC(result);
    }

    [[nodiscard]] std::string_view formatList(std::string_view language, std::span<const HaylenString> items, FormatterClient::ListType type) const {
        if (table == nullptr) {
            throw haylen::core::ContractError(HAYLEN_RESULT_UNSUPPORTED, std::string(kAbsent));
        }
        HaylenString result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->formatList(self, haylen::core::ContractValues::toC(language), items.data(), items.size(), static_cast<std::uint32_t>(type), &result, failure.getError());
        failure.check(code, kName, "formatList");
        return haylen::core::ContractValues::fromC(result);
    }

    [[nodiscard]] FormatterClient::Calendar getCalendar(std::string_view language) const {
        if (table == nullptr) {
            throw haylen::core::ContractError(HAYLEN_RESULT_UNSUPPORTED, std::string(kAbsent));
        }
        HaylenLocalizationFormatterCalendar result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->getCalendar(self, haylen::core::ContractValues::toC(language), &result, failure.getError());
        failure.check(code, kName, "getCalendar");
        return FormatterClient::Calendar::fromC(result);
    }

    [[nodiscard]] std::string_view getMonthName(std::string_view language, std::int32_t month, FormatterClient::Width width) const {
        if (table == nullptr) {
            throw haylen::core::ContractError(HAYLEN_RESULT_UNSUPPORTED, std::string(kAbsent));
        }
        HaylenString result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->getMonthName(self, haylen::core::ContractValues::toC(language), month, static_cast<std::uint32_t>(width), &result, failure.getError());
        failure.check(code, kName, "getMonthName");
        return haylen::core::ContractValues::fromC(result);
    }

    [[nodiscard]] std::string_view getDayName(std::string_view language, FormatterClient::Weekday day, FormatterClient::Width width) const {
        if (table == nullptr) {
            throw haylen::core::ContractError(HAYLEN_RESULT_UNSUPPORTED, std::string(kAbsent));
        }
        HaylenString result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->getDayName(self, haylen::core::ContractValues::toC(language), static_cast<std::uint32_t>(day), static_cast<std::uint32_t>(width), &result, failure.getError());
        failure.check(code, kName, "getDayName");
        return haylen::core::ContractValues::fromC(result);
    }

    [[nodiscard]] std::string_view getDayPeriodName(std::string_view language, FormatterClient::DayPeriod period) const {
        if (table == nullptr) {
            throw haylen::core::ContractError(HAYLEN_RESULT_UNSUPPORTED, std::string(kAbsent));
        }
        HaylenString result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->getDayPeriodName(self, haylen::core::ContractValues::toC(language), static_cast<std::uint32_t>(period), &result, failure.getError());
        failure.check(code, kName, "getDayPeriodName");
        return haylen::core::ContractValues::fromC(result);
    }

  private:
    const HaylenLocalizationFormatterTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::localization

namespace haylen::core {

template <> struct EnumNames<haylen::localization::FormatterClient::NumberStyle> : EnumTable<haylen::localization::FormatterClient::NumberStyle> {
    static constexpr std::array<Entry, 4> kNames{{{"decimal", Value::Decimal}, {"percent", Value::Percent}, {"currency", Value::Currency}, {"compact", Value::Compact}}};
};

template <> struct EnumNames<haylen::localization::FormatterClient::DateParts> : EnumTable<haylen::localization::FormatterClient::DateParts> {
    static constexpr std::array<Entry, 3> kNames{{{"date", Value::Date}, {"time", Value::Time}, {"dateAndTime", Value::DateAndTime}}};
};

template <> struct EnumNames<haylen::localization::FormatterClient::DateStyle> : EnumTable<haylen::localization::FormatterClient::DateStyle> {
    static constexpr std::array<Entry, 5> kNames{{{"short", Value::Short}, {"medium", Value::Medium}, {"long", Value::Long}, {"full", Value::Full}, {"month", Value::Month}}};
};

template <> struct EnumNames<haylen::localization::FormatterClient::TimeZone> : EnumTable<haylen::localization::FormatterClient::TimeZone> {
    static constexpr std::array<Entry, 2> kNames{{{"device", Value::Device}, {"offset", Value::Offset}}};
};

template <> struct EnumNames<haylen::localization::FormatterClient::ListType> : EnumTable<haylen::localization::FormatterClient::ListType> {
    static constexpr std::array<Entry, 2> kNames{{{"and", Value::And}, {"or", Value::Or}}};
};

template <> struct EnumNames<haylen::localization::FormatterClient::Weekday> : EnumTable<haylen::localization::FormatterClient::Weekday> {
    static constexpr std::array<Entry, 7> kNames{{{"sunday", Value::Sunday}, {"monday", Value::Monday}, {"tuesday", Value::Tuesday}, {"wednesday", Value::Wednesday}, {"thursday", Value::Thursday}, {"friday", Value::Friday}, {"saturday", Value::Saturday}}};
};

template <> struct EnumNames<haylen::localization::FormatterClient::Width> : EnumTable<haylen::localization::FormatterClient::Width> {
    static constexpr std::array<Entry, 2> kNames{{{"short", Value::Short}, {"long", Value::Long}}};
};

template <> struct EnumNames<haylen::localization::FormatterClient::HourCycle> : EnumTable<haylen::localization::FormatterClient::HourCycle> {
    static constexpr std::array<Entry, 2> kNames{{{"h12", Value::H12}, {"h23", Value::H23}}};
};

template <> struct EnumNames<haylen::localization::FormatterClient::DayPeriod> : EnumTable<haylen::localization::FormatterClient::DayPeriod> {
    static constexpr std::array<Entry, 2> kNames{{{"am", Value::Am}, {"pm", Value::Pm}}};
};

} // namespace haylen::core
