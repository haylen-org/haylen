#include "runtime/web/Formatter.hpp"

#include <emscripten/emscripten.h>

#include <cstdlib>
#include <utility>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/core/EnumNames.hpp"
#include "haylen/localization/FormatterRules.hpp"

// clang-format off
EM_JS(char*, haylen_js_format, (const char* request), {
    return stringToNewUTF8(Module.haylenRuntime.formatter.answer(UTF8ToString(request)));
});
// clang-format on

namespace haylen::platform::web {

std::string_view Formatter::formatNumber(std::string_view language, double value, const Client::NumberOptions& options) {
    localization::FormatterRules::checkNumber(value, options);
    core::Json request{{"kind", "number"}, {"language", language}, {"value", value}, {"style", core::EnumNames<Client::NumberStyle>::name(options.style)}, {"minimum", options.hasMinimumFractionDigits ? static_cast<int>(options.minimumFractionDigits) : -1}, {"maximum", options.hasMaximumFractionDigits ? static_cast<int>(options.maximumFractionDigits) : -1}, {"currency", options.currency}, {"grouping", options.grouping}};
    return keepText(std::move(request));
}

std::string_view Formatter::formatDate(std::string_view language, std::int64_t seconds, const Client::DateOptions& options) {
    localization::FormatterRules::checkDate(options);
    if (options.date == Client::DateStyle::Month && options.parts != Client::DateParts::Time) {
        return cldr.formatDate(language, seconds, options);
    }

    core::Json request{{"kind", "date"}, {"language", language}, {"seconds", seconds}, {"parts", core::EnumNames<Client::DateParts>::name(options.parts)}, {"date", core::EnumNames<Client::DateStyle>::name(options.date)}, {"timeZone", core::EnumNames<Client::TimeZone>::name(options.timeZone)}, {"offsetSeconds", options.offsetSeconds}};
    return keepText(std::move(request));
}

std::string_view Formatter::formatList(std::string_view language, std::span<const HaylenString> items, Client::ListType type) {
    core::Json texts = core::Json::array();
    for (const HaylenString& item : items) {
        texts.push_back(core::ContractValues::fromC(item));
    }

    core::Json request{{"kind", "list"}, {"language", language}, {"items", std::move(texts)}, {"type", core::EnumNames<Client::ListType>::name(type)}};
    return keepText(std::move(request));
}

Formatter::Client::Calendar Formatter::getCalendar(std::string_view language) {
    const core::Json answer = ask({{"kind", "calendar"}, {"language", language}});
    const core::Json& firstDay = answer.at("firstDay");
    const Client::Weekday weekday = firstDay.is_null() ? cldr.getCalendar(language).firstDay : static_cast<Client::Weekday>(firstDay.get<std::uint32_t>());
    const bool twentyFour = answer.at("hourCycle").get<std::string>() == "h23";
    return {.firstDay = weekday, .hourCycle = twentyFour ? Client::HourCycle::H23 : Client::HourCycle::H12};
}

std::string_view Formatter::getMonthName(std::string_view language, std::int32_t month, Client::Width width) {
    localization::FormatterRules::checkMonth(month);
    if (cldr.hasLanguage(language)) {
        return cldr.getMonthName(language, month, width);
    }

    return keepText({{"kind", "month"}, {"language", language}, {"month", month}, {"width", core::EnumNames<Client::Width>::name(width)}});
}

std::string_view Formatter::getDayName(std::string_view language, Client::Weekday day, Client::Width width) {
    if (cldr.hasLanguage(language)) {
        return cldr.getDayName(language, day, width);
    }

    return keepText({{"kind", "day"}, {"language", language}, {"day", static_cast<std::uint32_t>(day)}, {"width", core::EnumNames<Client::Width>::name(width)}});
}

std::string_view Formatter::getDayPeriodName(std::string_view language, Client::DayPeriod period) {
    if (cldr.hasLanguage(language)) {
        return cldr.getDayPeriodName(language, period);
    }

    return keepText({{"kind", "dayPeriod"}, {"language", language}, {"period", core::EnumNames<Client::DayPeriod>::name(period)}});
}

core::Json Formatter::ask(core::Json request) {
    request["fallback"] = localization::FormatterRules::kDefaultLanguage;
    char* text = haylen_js_format(request.dump(-1, ' ', false, core::Json::error_handler_t::replace).c_str());
    core::Json answer = core::Json::parse(text);
    std::free(text);
    if (answer.contains("code")) {
        throw core::ContractError(HAYLEN_RESULT_FAILED, answer.at("message").get<std::string>());
    }

    return answer;
}

std::string_view Formatter::keepText(core::Json request) {
    result = ask(std::move(request)).at("text").get<std::string>();
    return result;
}

} // namespace haylen::platform::web
