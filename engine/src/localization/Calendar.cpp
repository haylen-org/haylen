#include "haylen/localization/Calendar.hpp"

#include <ctime>
#include <format>
#include <limits>
#include <stdexcept>

#include "localization/LocalTime.hpp"

namespace haylen::localization {

int Calendar::getDaysInMonth(std::int64_t year, int month) {
    if (month < 1 || month > 12) {
        throw std::invalid_argument("A month runs from 1 for January to 12 for December.");
    }

    if (month == 2) {
        return isLeapYear(year) ? 29 : 28;
    }

    return month == 4 || month == 6 || month == 9 || month == 11 ? 30 : 31;
}

// The count of days since 1970 by the algorithm of the proleptic Gregorian calendar that the C++ library uses for its own dates, of which the first was a Thursday.
FormatterClient::Weekday Calendar::getWeekday(std::int64_t year, int month, int day) {
    if (day < 1 || day > getDaysInMonth(year, month)) {
        throw std::invalid_argument("The day is not a day of its month.");
    }

    const std::int64_t shiftedYear = month <= 2 ? year - 1 : year;
    const std::int64_t era = (shiftedYear >= 0 ? shiftedYear : shiftedYear - 399) / 400;
    const std::int64_t yearOfEra = shiftedYear - era * 400;
    const std::int64_t dayOfYear = (153 * (month > 2 ? month - 3 : month + 9) + 2) / 5 + day - 1;
    const std::int64_t dayOfEra = yearOfEra * 365 + yearOfEra / 4 - yearOfEra / 100 + dayOfYear;
    const std::int64_t days = era * 146097 + dayOfEra - 719468;
    const std::int64_t weekday = ((days % 7) + 11) % 7;
    return static_cast<FormatterClient::Weekday>(weekday);
}

bool Calendar::isLeapYear(std::int64_t year) noexcept {
    return (year % 4 == 0 && year % 100 != 0) || year % 400 == 0;
}

// The civil date of a day count since 1970, by the algorithm of the weekdays read the other way.
Calendar::Fields Calendar::toFields(std::int64_t seconds, int offsetMinutes) {
    const std::int64_t shift = static_cast<std::int64_t>(offsetMinutes) * 60;
    if ((shift > 0 && seconds > std::numeric_limits<std::int64_t>::max() - shift) || (shift < 0 && seconds < std::numeric_limits<std::int64_t>::min() - shift)) {
        throw std::invalid_argument("The moment is too far from 1970 to shift by the time zone offset.");
    }

    const std::int64_t shifted = seconds + shift;
    std::int64_t days = shifted / 86400;
    std::int64_t rest = shifted % 86400;
    if (rest < 0) {
        rest += 86400;
        --days;
    }

    const std::int64_t counted = days + 719468;
    const std::int64_t era = (counted >= 0 ? counted : counted - 146096) / 146097;
    const std::int64_t dayOfEra = counted - era * 146097;
    const std::int64_t yearOfEra = (dayOfEra - dayOfEra / 1460 + dayOfEra / 36524 - dayOfEra / 146096) / 365;
    const std::int64_t dayOfYear = dayOfEra - (365 * yearOfEra + yearOfEra / 4 - yearOfEra / 100);
    const std::int64_t monthIndex = (5 * dayOfYear + 2) / 153;
    Fields fields;
    fields.day = static_cast<int>(dayOfYear - (153 * monthIndex + 2) / 5 + 1);
    fields.month = static_cast<int>(monthIndex < 10 ? monthIndex + 3 : monthIndex - 9);
    fields.year = yearOfEra + era * 400 + (fields.month <= 2 ? 1 : 0);
    fields.hour = static_cast<int>(rest / 3600);
    fields.minute = static_cast<int>(rest % 3600 / 60);
    fields.weekday = static_cast<FormatterClient::Weekday>(((days % 7) + 11) % 7);
    return fields;
}

Calendar::Fields Calendar::toLocalFields(std::int64_t seconds) {
    // The system converts only the moments that its own time type and calendar hold, such as none before 1970 on Windows.
    const auto moment = static_cast<std::time_t>(seconds);
    std::tm local{};
    if (!LocalTime::convert(moment, local)) {
        throw std::invalid_argument(std::format("The system cannot express the moment {} in the time zone of the device.", seconds));
    }

    return {.year = std::int64_t{local.tm_year} + 1900, .month = local.tm_mon + 1, .day = local.tm_mday, .hour = local.tm_hour, .minute = local.tm_min, .weekday = static_cast<FormatterClient::Weekday>(local.tm_wday)};
}

} // namespace haylen::localization
