#include "haylen/localization/Calendar.hpp"

#include <stdexcept>

#include "localization/LocaleData.hpp"

namespace haylen::localization {

Calendar::Weekday Calendar::getFirstDay(std::string_view language) noexcept {
    return LocaleData::find(language).firstDay;
}

std::string_view Calendar::getDayName(std::string_view language, Weekday day, Width width) noexcept {
    const LocaleData::Locale& locale = LocaleData::find(language);
    const auto index = static_cast<std::size_t>(day);
    return width == Width::Short ? locale.shortDays[index] : locale.days[index];
}

std::string_view Calendar::getMonthName(std::string_view language, int month, Width width) {
    if (month < 1 || month > 12) {
        throw std::invalid_argument("A month runs from 1 for January to 12 for December.");
    }

    const LocaleData::Locale& locale = LocaleData::find(language);
    const auto index = static_cast<std::size_t>(month - 1);
    return width == Width::Short ? locale.shortMonths[index] : locale.months[index];
}

// The clock counts twelve hours where the time of the language shows the period of the day.
Calendar::HourCycle Calendar::getHourCycle(std::string_view language) noexcept {
    return LocaleData::find(language).time.find("{a}") != std::string_view::npos ? HourCycle::H12 : HourCycle::H23;
}

std::string_view Calendar::getDayPeriodName(std::string_view language, bool afternoon) noexcept {
    const LocaleData::Locale& locale = LocaleData::find(language);
    return afternoon ? locale.pm : locale.am;
}

int Calendar::getDaysInMonth(std::int64_t year, int month) {
    if (month < 1 || month > 12) {
        throw std::invalid_argument("A month runs from 1 for January to 12 for December.");
    }

    if (month == 2) {
        return isLeapYear(year) ? 29 : 28;
    }

    return month == 4 || month == 6 || month == 9 || month == 11 ? 30 : 31;
}

// The count of days since 1970 by the algorithm of the proleptic Gregorian calendar that the date format uses, of which the first was a Thursday.
Calendar::Weekday Calendar::getWeekday(std::int64_t year, int month, int day) {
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
    return static_cast<Weekday>(weekday);
}

bool Calendar::isLeapYear(std::int64_t year) noexcept {
    return (year % 4 == 0 && year % 100 != 0) || year % 400 == 0;
}

} // namespace haylen::localization
