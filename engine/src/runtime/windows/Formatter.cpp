#include "runtime/windows/Formatter.hpp"

#include <array>
#include <cstdlib>
#include <format>
#include <stdexcept>
#include <vector>

#include "haylen/core/ContractError.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/localization/FormatterRules.hpp"

namespace haylen::platform::windows {

// Every function but the one of the lists of a type comes with the ICU of Windows 10 1903, the oldest Windows that Haylen runs on.
Formatter::Formatter() {
    icu.reset(LoadLibraryExW(L"icu.dll", nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32));
    if (!icu) {
        throw std::runtime_error("Windows holds no \"icu.dll\", which Windows 10 1903 and later hold, so Haylen does not run on this version of Windows.");
    }

    openNumbers = find<OpenNumbers>("unum_open");
    setNumberAttribute = find<SetNumberAttribute>("unum_setAttribute");
    setNumberText = find<SetNumberText>("unum_setTextAttribute");
    formatDouble = find<FormatDouble>("unum_formatDouble");
    closeNumbers = find<Close>("unum_close");
    openDateFormat = find<OpenDates>("udat_open");
    formatMoment = find<FormatMoment>("udat_format");
    getSymbol = find<GetSymbol>("udat_getSymbols");
    closeDates = find<Close>("udat_close");
    openList = find<OpenList>("ulistfmt_open");
    openListOfType = find<OpenListOfType>("ulistfmt_openForType");
    formatItems = find<FormatItems>("ulistfmt_format");
    closeList = find<Close>("ulistfmt_close");
    openCalendar = find<OpenCalendar>("ucal_open");
    getCalendarAttribute = find<GetCalendarAttribute>("ucal_getAttribute");
    closeCalendar = find<Close>("ucal_close");
    openPatterns = find<OpenPatterns>("udatpg_open");
    bestPattern = find<BestPattern>("udatpg_getBestPattern");
    closePatterns = find<Close>("udatpg_close");
    forLanguageTag = find<ForLanguageTag>("uloc_forLanguageTag");
}

std::string_view Formatter::formatNumber(std::string_view language, double value, const Client::NumberOptions& options) {
    localization::FormatterRules::checkNumber(value, options);
    if (options.style == Client::NumberStyle::Compact && cldr.hasLanguage(language)) {
        return cldr.formatNumber(language, value, options);
    }

    int style = kNumberDecimal;
    switch (options.style) {
    case Client::NumberStyle::Decimal:
        break;
    case Client::NumberStyle::Percent:
        style = kNumberPercent;
        break;
    case Client::NumberStyle::Currency:
        style = kNumberCurrency;
        break;
    case Client::NumberStyle::Compact:
        style = kNumberCompact;
        break;
    }

    Status status = 0;
    const std::string locale = toLocale(language);
    const Object format(openNumbers(style, nullptr, 0, locale.c_str(), nullptr, &status), closeNumbers);
    check(status, language);

    // The code of a currency also sets the fraction digits of its amounts, which the options of the call then change.
    if (options.style == Client::NumberStyle::Currency) {
        const std::wstring code = core::WideText::toWide(options.currency);
        setNumberText(format.get(), kCurrencyCode, code.c_str(), static_cast<std::int32_t>(code.size()), &status);
        check(status, language);
    }

    setNumberAttribute(format.get(), kGroupingUsed, options.grouping ? 1 : 0);
    setNumberAttribute(format.get(), kMinimumGroupingDigits, cldr.getMinimumGroupingDigits(language));
    setNumberAttribute(format.get(), kRoundingMode, kRoundHalfUp);
    if (options.hasMinimumFractionDigits) {
        setNumberAttribute(format.get(), kMinimumFractionDigits, static_cast<std::int32_t>(options.minimumFractionDigits));
    }

    if (options.hasMaximumFractionDigits) {
        setNumberAttribute(format.get(), kMaximumFractionDigits, static_cast<std::int32_t>(options.maximumFractionDigits));
    }

    const auto writeNumber = [&](double number) { return write(language, [&](wchar_t* text, std::int32_t capacity, Status* written) { return formatDouble(format.get(), number, text, capacity, nullptr, written); }); };

    if (value > 0.0) {
        return writeNumber(value);
    }

    // ICU writes a number that rounds to zero from below as "-0", which reads as no number to people.
    const std::string text(writeNumber(value));
    return writeNumber(writeNumber(-0.0) == text ? 0.0 : value);
}

std::string_view Formatter::formatDate(std::string_view language, std::int64_t seconds, const Client::DateOptions& options) {
    localization::FormatterRules::checkDate(options);
    if (options.date == Client::DateStyle::Month && options.parts != Client::DateParts::Time) {
        return cldr.formatDate(language, seconds, options);
    }

    const int timeStyle = options.parts == Client::DateParts::Date ? kDateNone : kTimeShort;
    const int dateStyle = options.parts == Client::DateParts::Time ? kDateNone : toDateStyle(options.date);
    const std::wstring zone = toZone(options);
    const Object format = openDates(language, timeStyle, dateStyle, zone);
    const double moment = static_cast<double>(seconds) * 1000.0;
    return write(language, [&](wchar_t* text, std::int32_t capacity, Status* status) { return formatMoment(format.get(), moment, text, capacity, nullptr, status); });
}

// The ICU of Windows 10 1903 joins lists only with "and", so a list joined with "or" on that Windows comes from the formatter of the CLDR.
std::string_view Formatter::formatList(std::string_view language, std::span<const HaylenString> items, Client::ListType type) {
    if (openListOfType == nullptr && type == Client::ListType::Or) {
        return cldr.formatList(language, items, type);
    }

    Status status = 0;
    const std::string locale = toLocale(language);
    void* const opened = openListOfType == nullptr ? openList(locale.c_str(), &status) : openListOfType(locale.c_str(), static_cast<int>(type), kListWide, &status);
    const Object format(opened, closeList);
    check(status, language);

    std::vector<std::wstring> texts;
    texts.reserve(items.size());
    std::vector<const wchar_t*> pointers;
    std::vector<std::int32_t> lengths;
    for (const HaylenString& item : items) {
        const std::wstring& text = texts.emplace_back(core::WideText::toWide(core::ContractValues::fromC(item)));
        pointers.push_back(text.c_str());
        lengths.push_back(static_cast<std::int32_t>(text.size()));
    }

    const auto count = static_cast<std::int32_t>(items.size());
    return write(language, [&](wchar_t* text, std::int32_t capacity, Status* written) { return formatItems(format.get(), pointers.data(), lengths.data(), count, text, capacity, written); });
}

// The skeleton `j` asks for the hour of the clock of the language, whose pattern writes `H` or `k` on a clock of 24 hours.
Formatter::Client::Calendar Formatter::getCalendar(std::string_view language) {
    Status status = 0;
    const std::string locale = toLocale(language);
    const Object calendar(openCalendar(nullptr, 0, locale.c_str(), kGregorian, &status), closeCalendar);
    check(status, language);
    const std::int32_t firstDay = getCalendarAttribute(calendar.get(), kFirstDayOfWeek);

    const Object patterns(openPatterns(locale.c_str(), &status), closePatterns);
    check(status, language);
    const std::string_view hour = write(language, [&](wchar_t* text, std::int32_t capacity, Status* written) { return bestPattern(patterns.get(), L"j", 1, text, capacity, written); });
    const bool twentyFour = hour.find_first_of("Hk") != std::string_view::npos;
    return {.firstDay = static_cast<Client::Weekday>(firstDay - 1), .hourCycle = twentyFour ? Client::HourCycle::H23 : Client::HourCycle::H12};
}

std::string_view Formatter::getMonthName(std::string_view language, std::int32_t month, Client::Width width) {
    localization::FormatterRules::checkMonth(month);
    const Object format = openDates(language, kDateNone, toDateStyle(Client::DateStyle::Short), {});
    const int type = width == Client::Width::Long ? kStandaloneMonths : kStandaloneShortMonths;
    return write(language, [&](wchar_t* text, std::int32_t capacity, Status* status) { return getSymbol(format.get(), type, month - 1, text, capacity, status); });
}

// The days of ICU count from 1 for Sunday.
std::string_view Formatter::getDayName(std::string_view language, Client::Weekday day, Client::Width width) {
    const Object format = openDates(language, kDateNone, toDateStyle(Client::DateStyle::Short), {});
    const int type = width == Client::Width::Long ? kStandaloneWeekdays : kStandaloneShortWeekdays;
    const auto index = static_cast<std::int32_t>(day) + 1;
    return write(language, [&](wchar_t* text, std::int32_t capacity, Status* status) { return getSymbol(format.get(), type, index, text, capacity, status); });
}

std::string_view Formatter::getDayPeriodName(std::string_view language, Client::DayPeriod period) {
    const Object format = openDates(language, kDateNone, toDateStyle(Client::DateStyle::Short), {});
    const auto index = static_cast<std::int32_t>(period);
    return write(language, [&](wchar_t* text, std::int32_t capacity, Status* status) { return getSymbol(format.get(), kAmPm, index, text, capacity, status); });
}

// ICU names a locale by an identifier of its own, which it reads from the language tag.
std::string Formatter::toLocale(std::string_view language) const {
    const std::string tag(language);
    std::array<char, kLocaleCapacity> locale{};
    Status status = 0;
    const std::int32_t length = forLanguageTag(tag.c_str(), locale.data(), kLocaleCapacity, nullptr, &status);
    check(status, language);
    return {locale.data(), static_cast<std::size_t>(length)};
}

// An empty zone is the zone of the device.
Formatter::Object Formatter::openDates(std::string_view language, int timeStyle, int dateStyle, std::wstring_view zone) const {
    Status status = 0;
    const std::string locale = toLocale(language);
    const wchar_t* const zoneId = zone.empty() ? nullptr : zone.data();
    Object format(openDateFormat(timeStyle, dateStyle, locale.c_str(), zoneId, static_cast<std::int32_t>(zone.size()), nullptr, 0, &status), closeDates);
    check(status, language);
    return format;
}

void Formatter::check(Status status, std::string_view language) {
    if (status > 0) {
        throw core::ContractError(HAYLEN_RESULT_FAILED, std::format("Windows could not format the text of the language \"{}\".", language));
    }
}

// The styles of ICU run from 0 for the full style to 3 for the short one.
int Formatter::toDateStyle(Client::DateStyle style) noexcept {
    return 3 - static_cast<int>(style);
}

std::wstring Formatter::toZone(const Client::DateOptions& options) {
    if (options.timeZone == Client::TimeZone::Device) {
        return {};
    }

    const int seconds = std::abs(options.offsetSeconds);
    const wchar_t sign = options.offsetSeconds < 0 ? L'-' : L'+';
    return std::format(L"GMT{}{:02}:{:02}:{:02}", sign, seconds / 3600, seconds / 60 % 60, seconds % 60);
}

} // namespace haylen::platform::windows
