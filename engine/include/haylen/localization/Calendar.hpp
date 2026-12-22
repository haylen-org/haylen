#pragma once

#include <cstdint>

#include "haylen/localization/FormatterClient.hpp"

namespace haylen::localization {

// The arithmetic of the Gregorian calendar, which date and time pickers lay out by: the lengths of its months, the day of the week of a date and the fields of a moment. Every year of the proleptic Gregorian calendar is valid. The names of the days and months and the facts of a language come from the formatter, `FormatterClient`.
class Calendar final {
  public:
    // The fields of a moment in a time zone, with the month from 1.
    struct Fields {
        std::int64_t year = 1970;
        int month = 1;
        int day = 1;
        int hour = 0;
        int minute = 0;
        FormatterClient::Weekday weekday = FormatterClient::Weekday::Thursday;
    };

    // Throws `std::invalid_argument` for a month outside 1 to 12.
    [[nodiscard]] static int getDaysInMonth(std::int64_t year, int month);

    // Throws `std::invalid_argument` for a day that its month does not have.
    [[nodiscard]] static FormatterClient::Weekday getWeekday(std::int64_t year, int month, int day);

    [[nodiscard]] static bool isLeapYear(std::int64_t year) noexcept;

    // The fields of the moment in Unix seconds at a fixed offset in minutes from UTC. Throws `std::invalid_argument` for a moment that the offset moves beyond the range of the seconds.
    [[nodiscard]] static Fields toFields(std::int64_t seconds, int offsetMinutes);

    // The fields of the moment in Unix seconds in the time zone of the device. Throws `std::invalid_argument` for a moment that the system cannot express in that zone.
    [[nodiscard]] static Fields toLocalFields(std::int64_t seconds);
};

} // namespace haylen::localization
