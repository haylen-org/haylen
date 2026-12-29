#import "runtime/apple/Formatter.hpp"

#import <Foundation/Foundation.h>

#include <cmath>
#include <cstddef>

#include "haylen/core/ContractValues.hpp"
#include "haylen/localization/FormatterRules.hpp"
#import "runtime/apple/Strings.hpp"
#include "runtime/cldr/Decimal.hpp"

namespace haylen::platform::apple {

std::string_view Formatter::formatNumber(std::string_view language, double value, const Client::NumberOptions& options) {
    localization::FormatterRules::checkNumber(value, options);
    if (options.style == Client::NumberStyle::Compact) {
        return cldr.formatNumber(language, value, options);
    }

    const bool amount = options.style == Client::NumberStyle::Currency;
    NSNumberFormatter* formatter = [[NSNumberFormatter alloc] init];
    formatter.locale = toLocale(language, amount ? options.currency : std::string_view());
    formatter.numberStyle = options.style == Client::NumberStyle::Percent ? NSNumberFormatterPercentStyle : amount ? NSNumberFormatterCurrencyStyle : NSNumberFormatterDecimalStyle;
    if (amount) {
        formatter.currencyCode = Strings::toNSString(options.currency);
    }

    formatter.usesGroupingSeparator = options.grouping;
    formatter.roundingMode = NSNumberFormatterRoundHalfUp;
    if (options.minimumFractionDigits >= 0) {
        formatter.minimumFractionDigits = static_cast<NSUInteger>(options.minimumFractionDigits);
    }

    if (options.maximumFractionDigits >= 0) {
        formatter.maximumFractionDigits = static_cast<NSUInteger>(options.maximumFractionDigits);
    }

    // Foundation multiplies a percentage in binary, which turns the tie of 0.285 into 28.499999999999996, so the digits of the number move two places instead.
    double shown = value;
    if (options.style == Client::NumberStyle::Percent) {
        cldr::Decimal percentage(value);
        percentage.shift(2);
        shown = std::copysign(percentage.getMagnitude(), value);
        formatter.multiplier = @1;
    }

    // Foundation writes a number that rounds to zero from below as "-0", which reads as no number to people.
    NSString* text = [formatter stringFromNumber:@(shown)];
    if (value <= 0.0 && [text isEqualToString:[formatter stringFromNumber:@(-0.0)]]) {
        text = [formatter stringFromNumber:@(0.0)];
    }

    result = text.UTF8String;
    return result;
}

std::string_view Formatter::formatDate(std::string_view language, std::int64_t seconds, const Client::DateOptions& options) {
    localization::FormatterRules::checkDate(options);
    if (options.date == Client::DateStyle::Month && options.parts != Client::DateParts::Time) {
        return cldr.formatDate(language, seconds, options);
    }

    NSDateFormatter* formatter = makeDateFormatter(language);
    formatter.dateStyle = options.parts == Client::DateParts::Time ? NSDateFormatterNoStyle : kDateStyles[static_cast<std::size_t>(options.date)];
    formatter.timeStyle = options.parts == Client::DateParts::Date ? NSDateFormatterNoStyle : NSDateFormatterShortStyle;
    formatter.timeZone = options.timeZone == Client::TimeZone::Offset ? [NSTimeZone timeZoneForSecondsFromGMT:options.offsetMinutes * 60] : NSTimeZone.localTimeZone;

    NSDate* moment = [NSDate dateWithTimeIntervalSince1970:static_cast<NSTimeInterval>(seconds)];
    result = [formatter stringFromDate:moment].UTF8String;
    return result;
}

std::string_view Formatter::formatList(std::string_view language, std::span<const HaylenString> items, Client::ListType type) {
    if (type == Client::ListType::Or) {
        return cldr.formatList(language, items, type);
    }

    NSMutableArray<NSString*>* texts = [NSMutableArray arrayWithCapacity:items.size()];
    for (const HaylenString& item : items) {
        [texts addObject:Strings::toNSString(core::ContractValues::fromC(item))];
    }

    NSListFormatter* formatter = [[NSListFormatter alloc] init];
    formatter.locale = toLocale(language, {});
    result = [formatter stringFromItems:texts].UTF8String;
    return result;
}

// The template `j` asks for the hour of the clock of the language, whose pattern writes `H` or `k` on a clock of 24 hours, and the days of Foundation count from 1 for Sunday.
Formatter::Client::Calendar Formatter::getCalendar(std::string_view language) {
    NSLocale* locale = toLocale(language, {});
    NSCalendar* calendar = [NSCalendar calendarWithIdentifier:NSCalendarIdentifierGregorian];
    calendar.locale = locale;
    NSString* hour = [NSDateFormatter dateFormatFromTemplate:@"j" options:0 locale:locale];
    const bool twentyFour = [hour rangeOfCharacterFromSet:[NSCharacterSet characterSetWithCharactersInString:@"Hk"]].location != NSNotFound;
    return {.firstDay = static_cast<Client::Weekday>(calendar.firstWeekday - 1), .hourCycle = twentyFour ? Client::HourCycle::H23 : Client::HourCycle::H12};
}

std::string_view Formatter::getMonthName(std::string_view language, std::int32_t month, Client::Width width) {
    localization::FormatterRules::checkMonth(month);
    NSDateFormatter* formatter = makeDateFormatter(language);
    NSArray<NSString*>* names = width == Client::Width::Long ? formatter.standaloneMonthSymbols : formatter.shortStandaloneMonthSymbols;
    result = names[static_cast<NSUInteger>(month - 1)].UTF8String;
    return result;
}

std::string_view Formatter::getDayName(std::string_view language, Client::Weekday day, Client::Width width) {
    NSDateFormatter* formatter = makeDateFormatter(language);
    NSArray<NSString*>* names = width == Client::Width::Long ? formatter.standaloneWeekdaySymbols : formatter.shortStandaloneWeekdaySymbols;
    result = names[static_cast<NSUInteger>(day)].UTF8String;
    return result;
}

std::string_view Formatter::getDayPeriodName(std::string_view language, Client::DayPeriod period) {
    NSDateFormatter* formatter = makeDateFormatter(language);
    result = (period == Client::DayPeriod::Am ? formatter.AMSymbol : formatter.PMSymbol).UTF8String;
    return result;
}

NSLocale* Formatter::toLocale(std::string_view language, std::string_view currency) {
    NSString* identifier = [NSLocale canonicalLocaleIdentifierFromString:Strings::toNSString(language)];
    if (!currency.empty()) {
        NSMutableDictionary<NSString*, NSString*>* components = [[NSLocale componentsFromLocaleIdentifier:identifier] mutableCopy];
        components[NSLocaleCurrencyCode] = Strings::toNSString(currency);
        identifier = [NSLocale localeIdentifierFromComponents:components];
    }

    return [NSLocale localeWithLocaleIdentifier:identifier];
}

NSDateFormatter* Formatter::makeDateFormatter(std::string_view language) {
    NSDateFormatter* formatter = [[NSDateFormatter alloc] init];
    formatter.locale = toLocale(language, {});
    formatter.calendar = [NSCalendar calendarWithIdentifier:NSCalendarIdentifierGregorian];
    return formatter;
}

} // namespace haylen::platform::apple
