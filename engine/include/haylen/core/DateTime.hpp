#pragma once

#include <array>
#include <chrono>
#include <compare>
#include <cstdint>
#include <string>
#include <string_view>

#include "haylen/core/EnumTable.hpp"

namespace haylen::core {

// A moment in time with the precision of a millisecond, kept in UTC, for the dates that an app stores, sends and counts with. Two moments compare and subtract the same way however they were made. A moment lies in the years 0000 to 9999, which ISO 8601 writes with four digits, and a function that would leave them throws `std::runtime_error`. An offset is the distance of a wall clock from UTC in minutes, from -1439 to 1439, such as -180 in São Paulo. The formatter of `localization` writes the dates that people read, in their language and time zone.
class DateTime final {
  public:
    enum class Unit : std::uint8_t {
        Millis,
        Second,
        Minute,
        Hour,
        Day,
        Week,
        Month,
        Year,
    };

    // What a wall clock and a calendar show. The weekday goes from 1 on Monday to 7 on Sunday and the day of the year from 1, and `fromFields` reads neither.
    struct Fields {
        int year = 1970;
        int month = 1;
        int day = 1;
        int hour = 0;
        int minute = 0;
        int second = 0;
        int millis = 0;
        int offset = 0;
        int weekday = 0;
        int yearDay = 0;
    };

    // A distance on the calendar and the clock, whose parts add up and may be negative.
    struct Delta {
        std::int64_t years = 0;
        std::int64_t months = 0;
        std::int64_t weeks = 0;
        std::int64_t days = 0;
        std::int64_t hours = 0;
        std::int64_t minutes = 0;
        std::int64_t seconds = 0;
        std::int64_t millis = 0;
    };

    // The first moment of 1970 in UTC, where the times of Unix start.
    DateTime() = default;

    [[nodiscard]] static DateTime now();
    [[nodiscard]] static DateTime fromTime(std::chrono::system_clock::time_point time);
    [[nodiscard]] static DateTime fromMillis(std::int64_t millis);

    // Reads the seconds since 1970 that servers and `os.time` of Lua give.
    [[nodiscard]] static DateTime fromSeconds(std::int64_t seconds);

    // Returns the moment that a wall clock shows at the offset of the fields. Throws `std::runtime_error` for a field out of its range or a day that the month lacks.
    [[nodiscard]] static DateTime fromFields(const Fields& fields);

    // Reads a text of ISO 8601: a date, or a date and a time with a `T` or a space between them, a fraction of a second and an offset, such as `2026-06-21T09:30:00-03:00`. A text without an offset is in UTC. Throws `std::runtime_error` for any other text.
    [[nodiscard]] static DateTime parse(std::string_view text);

    [[nodiscard]] std::chrono::system_clock::time_point getTime() const noexcept;
    [[nodiscard]] std::int64_t getMillis() const noexcept {
        return milliseconds;
    }

    // The whole seconds since 1970, rounded down, which the formatter of `localization` takes.
    [[nodiscard]] std::int64_t getSeconds() const noexcept;
    [[nodiscard]] Fields getFields(int offset = 0) const;

    // Whether the year of the moment in UTC has 366 days, and the days that its month has.
    [[nodiscard]] bool isLeapYear() const;
    [[nodiscard]] int getDaysInMonth() const;

    // Writes the moment as ISO 8601, which `parse` reads back, with a `Z` for UTC and with the milliseconds only when it has any.
    [[nodiscard]] std::string toIso(int offset = 0) const;

    // Writes the moment by a pattern of `strftime`, such as `%Y-%m-%d`, with the names of days and months in English, for file names, logs and protocols.
    [[nodiscard]] std::string format(const std::string& pattern, int offset = 0) const;

    // Returns the moment that lies the distance after or before this one. The years and the months follow the calendar, so one month after January 31 is the last day of February.
    [[nodiscard]] DateTime add(const Delta& delta) const;
    [[nodiscard]] DateTime subtract(const Delta& delta) const;

    // Returns the whole units from the other moment to this one, negative when this one comes first. The months and the years are those of the calendar.
    [[nodiscard]] std::int64_t since(const DateTime& other, Unit unit) const;

    // Returns the first or the last millisecond of the unit around this moment in UTC, where a week starts on Monday.
    [[nodiscard]] DateTime startOf(Unit unit) const;
    [[nodiscard]] DateTime endOf(Unit unit) const;

    friend auto operator<=>(const DateTime&, const DateTime&) = default;

  private:
    // The calendar that counts for every moment.
    struct Calendar;

    explicit DateTime(std::int64_t sinceEpoch) noexcept : milliseconds(sinceEpoch) {}

    std::int64_t milliseconds = 0;
};

template <> struct EnumNames<DateTime::Unit> : EnumTable<DateTime::Unit> {
    static constexpr std::array<Entry, 8> kNames{{{"millis", Value::Millis}, {"second", Value::Second}, {"minute", Value::Minute}, {"hour", Value::Hour}, {"day", Value::Day}, {"week", Value::Week}, {"month", Value::Month}, {"year", Value::Year}}};
};

} // namespace haylen::core
