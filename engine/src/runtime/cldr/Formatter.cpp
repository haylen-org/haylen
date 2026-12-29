#include "runtime/cldr/Formatter.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <utility>

#include "haylen/core/ContractValues.hpp"
#include "haylen/core/EnumNames.hpp"
#include "haylen/localization/FormatterRules.hpp"
#include "haylen/localization/PluralRules.hpp"
#include "runtime/cldr/DatePattern.hpp"

namespace haylen::platform::cldr {

std::string_view Formatter::formatNumber(std::string_view language, double value, const Client::NumberOptions& options) {
    localization::FormatterRules::checkNumber(value, options);
    const Locale& locale = findLocale(language);
    if (options.style == Client::NumberStyle::Compact) {
        result = writeCompact(language, locale, value, options);
        return result;
    }

    std::string symbol;
    std::string_view source = locale.decimal;
    Decimal shown(value);
    if (options.style == Client::NumberStyle::Percent) {
        source = locale.percent;
        shown.shift(2);
    } else if (options.style == Client::NumberStyle::Currency) {
        source = locale.currency;
        const auto known = locale.currencies.find(options.currency);
        symbol = known == locale.currencies.end() ? std::string(options.currency) : known->second;
    }

    const NumberPattern pattern(source);
    Digits fallback{.minimum = pattern.getMinimumFractionDigits(), .maximum = pattern.getMaximumFractionDigits()};
    if (options.style == Client::NumberStyle::Currency) {
        const int digits = locales->getCurrencyDigits(options.currency);
        fallback = {.minimum = digits, .maximum = digits};
    }

    const Digits digits = chooseDigits(options, fallback);
    result = pattern.write(locale, std::move(shown), digits.minimum, digits.maximum, options.grouping, symbol);
    return result;
}

// A number that rounds up into the next power takes the scale of that power, so 999 999 writes 1M and never 1000K.
std::string Formatter::writeCompact(std::string_view language, const Locale& locale, double value, const Client::NumberOptions& options) {
    const Decimal number(value);
    const Locale::Compact* scale = findScale(locale, number);
    Compacted shown = compact(scale, number, options);
    if (const Locale::Compact* reached = findScale(locale, shown.reached); reached != scale) {
        scale = reached;
        shown = compact(scale, shown.reached, options);
    }

    std::string_view source = "0";
    if (scale != nullptr) {
        const std::string_view category = core::EnumNames<localization::PluralRuleClient::Category>::name(localization::PluralRules::select(language, shown.rounded.getMagnitude()));
        const auto form = scale->forms.find(category);
        source = form == scale->forms.end() ? scale->forms.at("other") : form->second;
    }

    return NumberPattern::compact(source).write(locale, shown.rounded, shown.digits.minimum, shown.digits.maximum, options.grouping, {});
}

// The scale of a compact number is the largest power of ten of the locale that the number reaches, and a number below every power keeps no scale.
const Locale::Compact* Formatter::findScale(const Locale& locale, const Decimal& number) {
    const Locale::Compact* found = nullptr;
    for (const Locale::Compact& scale : locale.compact) {
        const bool reaches = number.countIntegerDigits() > scale.power;
        if (reaches && (found == nullptr || scale.power > found->power)) {
            found = &scale;
        }
    }

    return found;
}

// A compact number shows two significant digits below 10 and whole numbers above, unless the options give its fraction digits.
Formatter::Compacted Formatter::compact(const Locale::Compact* scale, const Decimal& number, const Client::NumberOptions& options) {
    int places = 0;
    if (scale != nullptr) {
        const int digits = NumberPattern::compact(scale->forms.at("other")).getScaleDigits();
        places = digits == 0 ? 0 : scale->power - digits + 1;
    }

    Decimal rounded = number;
    rounded.shift(-places);
    const int whole = rounded.countIntegerDigits();
    const Digits digits = chooseDigits(options, {.minimum = 0, .maximum = whole == 0 ? 2 : whole == 1 ? 1 : 0});
    rounded.round(digits.maximum);

    Decimal reached = rounded;
    reached.shift(places);
    return {.rounded = std::move(rounded), .reached = std::move(reached), .digits = digits};
}

// A minimum without a maximum raises the maximum to it, and a maximum without a minimum lowers the minimum to it.
Formatter::Digits Formatter::chooseDigits(const Client::NumberOptions& options, Digits fallback) {
    Digits digits = fallback;
    if (options.hasMinimumFractionDigits) {
        digits.minimum = static_cast<int>(options.minimumFractionDigits);
        digits.maximum = std::max(digits.maximum, digits.minimum);
    }

    if (options.hasMaximumFractionDigits) {
        digits.maximum = static_cast<int>(options.maximumFractionDigits);
        digits.minimum = std::min(digits.minimum, digits.maximum);
    }

    return digits;
}

// A moment with a date and a time joins them by the pattern of the style of its date, whose `{1}` is the date and `{0}` the time.
std::string_view Formatter::formatDate(std::string_view language, std::int64_t seconds, const Client::DateOptions& options) {
    localization::FormatterRules::checkDate(options);
    const Locale& locale = findLocale(language);
    const localization::Calendar::Fields fields = toFields(seconds, options);
    const auto style = static_cast<std::size_t>(options.date);

    std::string date;
    std::string time;
    if (options.parts != Client::DateParts::Time) {
        DatePattern::write(locale, locale.dates[style], fields, date);
    }

    if (options.parts != Client::DateParts::Date) {
        DatePattern::write(locale, locale.time, fields, time);
    }

    switch (options.parts) {
    case Client::DateParts::Date:
        result = std::move(date);
        break;
    case Client::DateParts::Time:
        result = std::move(time);
        break;
    case Client::DateParts::DateAndTime:
        result = substitute(locale.dateTimes[style], time, date);
        break;
    }

    return result;
}

// Two items take the pattern of two, and a longer list joins its last two items by the pattern of its end, each earlier item but the first by the pattern of its middle and the first by the pattern of its start.
std::string_view Formatter::formatList(std::string_view language, std::span<const HaylenString> items, Client::ListType type) {
    const Locale& locale = findLocale(language);
    const std::array<std::string, 4>& patterns = type == Client::ListType::And ? locale.andList : locale.orList;
    const std::size_t count = items.size();
    if (count == 0) {
        result.clear();
        return result;
    }

    if (count == 1) {
        result = core::ContractValues::fromC(items[0]);
        return result;
    }

    if (count == 2) {
        result = substitute(patterns[0], core::ContractValues::fromC(items[0]), core::ContractValues::fromC(items[1]));
        return result;
    }

    std::string joined = substitute(patterns[3], core::ContractValues::fromC(items[count - 2]), core::ContractValues::fromC(items[count - 1]));
    for (std::size_t index = count - 2; index > 1; --index) {
        joined = substitute(patterns[2], core::ContractValues::fromC(items[index - 1]), joined);
    }

    result = substitute(patterns[1], core::ContractValues::fromC(items[0]), joined);
    return result;
}

// A time pattern that writes the hour with `H` counts the hours from 0 to 23, and one with `h` counts them from 1 to 12.
Formatter::Client::Calendar Formatter::getCalendar(std::string_view language) {
    const Locale& locale = findLocale(language);
    const bool twentyFour = locale.time.find('H') != std::string::npos;
    return {.firstDay = static_cast<Client::Weekday>(locale.firstDay), .hourCycle = twentyFour ? Client::HourCycle::H23 : Client::HourCycle::H12};
}

std::string_view Formatter::getMonthName(std::string_view language, std::int32_t month, Client::Width width) {
    localization::FormatterRules::checkMonth(month);
    const Locale& locale = findLocale(language);
    const auto index = static_cast<std::size_t>(month - 1);
    return width == Client::Width::Long ? locale.standaloneMonths[index] : locale.standaloneShortMonths[index];
}

std::string_view Formatter::getDayName(std::string_view language, Client::Weekday day, Client::Width width) {
    const Locale& locale = findLocale(language);
    const auto index = static_cast<std::size_t>(day);
    return width == Client::Width::Long ? locale.standaloneDays[index] : locale.standaloneShortDays[index];
}

std::string_view Formatter::getDayPeriodName(std::string_view language, Client::DayPeriod period) {
    const Locale& locale = findLocale(language);
    return period == Client::DayPeriod::Am ? locale.am : locale.pm;
}

bool Formatter::hasLanguage(std::string_view language) {
    return getLocales().has(language);
}

int Formatter::getMinimumGroupingDigits(std::string_view language) {
    return findLocale(language).minimumGroupingDigits;
}

Locales& Formatter::getLocales() {
    if (!locales) {
        locales.emplace();
    }

    return *locales;
}

const Locale& Formatter::findLocale(std::string_view language) {
    return getLocales().find(language);
}

std::string Formatter::substitute(std::string_view pattern, std::string_view first, std::string_view second) {
    std::string text;
    for (std::size_t index = 0; index < pattern.size(); ++index) {
        if (pattern.substr(index).starts_with("{0}")) {
            text += first;
            index += 2;
        } else if (pattern.substr(index).starts_with("{1}")) {
            text += second;
            index += 2;
        } else {
            text.push_back(pattern[index]);
        }
    }

    return text;
}

localization::Calendar::Fields Formatter::toFields(std::int64_t seconds, const Client::DateOptions& options) {
    if (options.timeZone == Client::TimeZone::Offset) {
        return localization::Calendar::toFields(seconds, options.offsetMinutes);
    }

    return localization::Calendar::toLocalFields(seconds);
}

} // namespace haylen::platform::cldr
