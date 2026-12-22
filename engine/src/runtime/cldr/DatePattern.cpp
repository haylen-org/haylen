#include "runtime/cldr/DatePattern.hpp"

#include <cstdlib>

namespace haylen::platform::cldr {

void DatePattern::write(const Locale& locale, std::string_view pattern, const localization::Calendar::Fields& fields, std::string& text) {
    bool quoted = false;
    std::size_t index = 0;
    while (index < pattern.size()) {
        const char letter = pattern[index];
        if (letter == '\'') {
            const bool doubled = index + 1 < pattern.size() && pattern[index + 1] == '\'';
            if (doubled) {
                text.push_back('\'');
                ++index;
            } else {
                quoted = !quoted;
            }

            ++index;
            continue;
        }

        const bool field = !quoted && ((letter >= 'a' && letter <= 'z') || (letter >= 'A' && letter <= 'Z'));
        if (!field) {
            text.push_back(letter);
            ++index;
            continue;
        }

        std::size_t count = 1;
        while (index + count < pattern.size() && pattern[index + count] == letter) {
            ++count;
        }

        writeField(locale, letter, count, fields, text);
        index += count;
    }
}

// The letters are those that `haylen_art.cldr_tables` lets the patterns of its locales hold, which it checks when it writes them.
void DatePattern::writeField(const Locale& locale, char letter, std::size_t count, const localization::Calendar::Fields& fields, std::string& text) {
    const auto month = static_cast<std::size_t>(fields.month - 1);
    const auto weekday = static_cast<std::size_t>(fields.weekday);
    const std::int64_t eraYear = fields.year > 0 ? fields.year : 1 - fields.year;
    const int twelveHour = fields.hour % 12 == 0 ? 12 : fields.hour % 12;
    const int localWeekday = (static_cast<int>(weekday) - locale.firstDay + 7) % 7 + 1;
    const bool numeric = count <= 2;
    switch (letter) {
    case 'G':
        text += locale.eras[fields.year > 0 ? 1 : 0];
        break;
    case 'y':
        writeNumber(locale, count == 2 ? eraYear % 100 : eraYear, count, text);
        break;
    case 'M':
        if (numeric) {
            writeNumber(locale, fields.month, count, text);
        } else {
            text += count == 3 ? locale.shortMonths[month] : locale.months[month];
        }

        break;
    case 'L':
        if (numeric) {
            writeNumber(locale, fields.month, count, text);
        } else {
            text += count == 3 ? locale.standaloneShortMonths[month] : locale.standaloneMonths[month];
        }

        break;
    case 'E':
        text += count == 4 ? locale.days[weekday] : locale.shortDays[weekday];
        break;
    case 'c':
        if (numeric) {
            writeNumber(locale, localWeekday, count, text);
        } else {
            text += count == 4 ? locale.standaloneDays[weekday] : locale.standaloneShortDays[weekday];
        }

        break;
    case 'a':
        text += fields.hour < 12 ? locale.am : locale.pm;
        break;
    case 'B':
        text += findPeriod(locale, fields);
        break;
    case 'd':
        writeNumber(locale, fields.day, count, text);
        break;
    case 'h':
        writeNumber(locale, twelveHour, count, text);
        break;
    case 'H':
        writeNumber(locale, fields.hour, count, text);
        break;
    case 'm':
        writeNumber(locale, fields.minute, count, text);
        break;
    default:
        break;
    }
}

void DatePattern::writeNumber(const Locale& locale, std::int64_t value, std::size_t width, std::string& text) {
    const std::string plain = std::to_string(std::llabs(value));
    if (value < 0) {
        text += locale.minusSign;
    }

    for (std::size_t pad = plain.size(); pad < width; ++pad) {
        text += locale.digits[0];
    }

    for (const char digit : plain) {
        text += locale.digits[static_cast<std::size_t>(digit - '0')];
    }
}

// A period runs from its first minute to the minute before the next one and may pass midnight, such as a night from 21:00 to 6:00, and a locale without the periods of a moment writes its half of the day.
std::string_view DatePattern::findPeriod(const Locale& locale, const localization::Calendar::Fields& fields) {
    const int minute = fields.hour * 60 + fields.minute;
    for (const Locale::Period& period : locale.periods) {
        const bool inside = period.from <= period.before ? minute >= period.from && minute < period.before : minute >= period.from || minute < period.before;
        if (inside) {
            return period.name;
        }
    }

    return fields.hour < 12 ? locale.am : locale.pm;
}

} // namespace haylen::platform::cldr
