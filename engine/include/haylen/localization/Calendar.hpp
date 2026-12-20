#pragma once

#include <algorithm>
#include <array>
#include <cstdint>
#include <optional>
#include <string_view>
#include <utility>

#include "haylen/core/EnumNames.hpp"

namespace haylen::localization {

// The facts of the Gregorian calendar as a language shows it, which date and time pickers lay out by: the day that starts its weeks, the names of its days and months, whether its clock counts twelve or twenty-four hours, and the lengths of its months. The Gregorian calendar is the one calendar that the catalog supports. The language is a tag in the canonical form that `Catalog::normalizeTag` returns, and a language that the tables lack takes the facts of its base language, or of English.
class Calendar final {
  public:
    enum class Weekday : std::uint8_t {
        Sunday,
        Monday,
        Tuesday,
        Wednesday,
        Thursday,
        Friday,
        Saturday,
    };

    // The long names, such as "Monday", and the short ones that the headers of a month show, such as "Mon".
    enum class Width : std::uint8_t {
        Short,
        Long,
    };

    // A clock of twelve hours with a period before and after noon, or of twenty-four hours from midnight.
    enum class HourCycle : std::uint8_t {
        H12,
        H23,
    };

    [[nodiscard]] static Weekday getFirstDay(std::string_view language) noexcept;
    [[nodiscard]] static std::string_view getDayName(std::string_view language, Weekday day, Width width) noexcept;

    // The month runs from 1 for January to 12. Throws `std::invalid_argument` for any other month.
    [[nodiscard]] static std::string_view getMonthName(std::string_view language, int month, Width width);

    [[nodiscard]] static HourCycle getHourCycle(std::string_view language) noexcept;

    // The name of the period before noon, or after it, that a clock of twelve hours shows next to the hour.
    [[nodiscard]] static std::string_view getDayPeriodName(std::string_view language, bool afternoon) noexcept;

    // Throws `std::invalid_argument` for a month outside 1 to 12.
    [[nodiscard]] static int getDaysInMonth(std::int64_t year, int month);

    // The day of the week of a date, which is valid for any year of the proleptic Gregorian calendar.
    [[nodiscard]] static Weekday getWeekday(std::int64_t year, int month, int day);

    [[nodiscard]] static bool isLeapYear(std::int64_t year) noexcept;
};

} // namespace haylen::localization

namespace haylen::core {

template <> struct EnumNames<haylen::localization::Calendar::Weekday> {
    using Value = haylen::localization::Calendar::Weekday;

    static constexpr std::array<std::pair<std::string_view, Value>, 7> kNames{{
        {"sunday", Value::Sunday},
        {"monday", Value::Monday},
        {"tuesday", Value::Tuesday},
        {"wednesday", Value::Wednesday},
        {"thursday", Value::Thursday},
        {"friday", Value::Friday},
        {"saturday", Value::Saturday},
    }};

    static std::optional<Value> fromName(std::string_view name) {
        const auto found = std::ranges::find(kNames, name, &std::pair<std::string_view, Value>::first);
        return found != kNames.end() ? std::optional(found->second) : std::nullopt;
    }
    static std::string_view name(Value value) {
        return std::ranges::find(kNames, value, &std::pair<std::string_view, Value>::second)->first;
    }
};

template <> struct EnumNames<haylen::localization::Calendar::Width> {
    using Value = haylen::localization::Calendar::Width;

    static constexpr std::array<std::pair<std::string_view, Value>, 2> kNames{{{"short", Value::Short}, {"long", Value::Long}}};

    static std::optional<Value> fromName(std::string_view name) {
        const auto found = std::ranges::find(kNames, name, &std::pair<std::string_view, Value>::first);
        return found != kNames.end() ? std::optional(found->second) : std::nullopt;
    }
    static std::string_view name(Value value) {
        return std::ranges::find(kNames, value, &std::pair<std::string_view, Value>::second)->first;
    }
};

template <> struct EnumNames<haylen::localization::Calendar::HourCycle> {
    using Value = haylen::localization::Calendar::HourCycle;

    static constexpr std::array<std::pair<std::string_view, Value>, 2> kNames{{{"h12", Value::H12}, {"h23", Value::H23}}};

    static std::optional<Value> fromName(std::string_view name) {
        const auto found = std::ranges::find(kNames, name, &std::pair<std::string_view, Value>::first);
        return found != kNames.end() ? std::optional(found->second) : std::nullopt;
    }
    static std::string_view name(Value value) {
        return std::ranges::find(kNames, value, &std::pair<std::string_view, Value>::second)->first;
    }
};

} // namespace haylen::core
