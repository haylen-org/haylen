#include "runtime/android/Formatter.hpp"

#include <format>
#include <utility>
#include <vector>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/core/Json.hpp"
#include "haylen/localization/FormatterRules.hpp"

namespace haylen::platform::android {

Formatter::Formatter(std::shared_ptr<Jni> value) : jni(std::move(value)) {
    const jclass formatter = jni->findClass("dev/haylen/HaylenFormatter");
    numberMethod = jni->findMethod(formatter, "formatNumber", "([BDIII[BZI)[B");
    dateMethod = jni->findMethod(formatter, "formatDate", "([BJIIZI)[B");
    listMethod = jni->findMethod(formatter, "formatList", "([B[BZ)[B");
    calendarMethod = jni->findMethod(formatter, "calendar", "([B)[I");
    monthMethod = jni->findMethod(formatter, "monthName", "([BIZ)[B");
    dayMethod = jni->findMethod(formatter, "dayName", "([BIZ)[B");
    periodMethod = jni->findMethod(formatter, "dayPeriodName", "([BI)[B");
    const Jni::Method orMethod = jni->findMethod(formatter, "joinsWithOr", "()Z");
    joinsWithOr = jni->callBoolean(orMethod).value_or(false);
    const Jni::Method groupingMethod = jni->findMethod(formatter, "choosesGroupingDigits", "()Z");
    choosesGroupingDigits = jni->callBoolean(groupingMethod).value_or(false);
}

std::string_view Formatter::formatNumber(std::string_view language, double value, const Client::NumberOptions& options) {
    localization::FormatterRules::checkNumber(value, options);
    const int groupingDigits = cldr.getMinimumGroupingDigits(language);
    const bool compact = options.style == Client::NumberStyle::Compact;
    const bool keepsThousands = options.grouping && groupingDigits > 1;
    if ((compact && cldr.hasLanguage(language)) || (keepsThousands && !choosesGroupingDigits)) {
        return cldr.formatNumber(language, value, options);
    }

    JNIEnv& env = jni->getEnv();
    const JavaLocalRef tag = Jni::toBytes(env, language);
    const JavaLocalRef currency = Jni::toBytes(env, options.currency);
    const auto style = static_cast<jint>(options.style);
    return keep(jni->callText(numberMethod, {{.l = tag.get()}, {.d = value}, {.i = style}, {.i = options.hasMinimumFractionDigits ? static_cast<jint>(options.minimumFractionDigits) : -1}, {.i = options.hasMaximumFractionDigits ? static_cast<jint>(options.maximumFractionDigits) : -1}, {.l = currency.get()}, {.z = Jni::toBoolean(options.grouping)}, {.i = groupingDigits}}), language);
}

std::string_view Formatter::formatDate(std::string_view language, std::int64_t seconds, const Client::DateOptions& options) {
    localization::FormatterRules::checkDate(options);
    if (options.date == Client::DateStyle::Month && options.parts != Client::DateParts::Time) {
        return cldr.formatDate(language, seconds, options);
    }

    JNIEnv& env = jni->getEnv();
    const JavaLocalRef tag = Jni::toBytes(env, language);
    const auto parts = static_cast<jint>(options.parts);
    const auto style = static_cast<jint>(options.date);
    const jboolean offset = Jni::toBoolean(options.timeZone == Client::TimeZone::Offset);
    return keep(jni->callText(dateMethod, {{.l = tag.get()}, {.j = seconds}, {.i = parts}, {.i = style}, {.z = offset}, {.i = options.offsetMinutes}}), language);
}

// The items cross as one JSON array, which Java reads into its list.
std::string_view Formatter::formatList(std::string_view language, std::span<const HaylenString> items, Client::ListType type) {
    if (type == Client::ListType::Or && !joinsWithOr) {
        return cldr.formatList(language, items, type);
    }

    core::Json texts = core::Json::array();
    for (const HaylenString& item : items) {
        texts.push_back(std::string(core::ContractValues::fromC(item)));
    }

    JNIEnv& env = jni->getEnv();
    const JavaLocalRef tag = Jni::toBytes(env, language);
    const JavaLocalRef list = Jni::toBytes(env, texts.dump(-1, ' ', false, core::Json::error_handler_t::replace));
    const jboolean joinedWithOr = Jni::toBoolean(type == Client::ListType::Or);
    return keep(jni->callText(listMethod, {{.l = tag.get()}, {.l = list.get()}, {.z = joinedWithOr}}), language);
}

Formatter::Client::Calendar Formatter::getCalendar(std::string_view language) {
    JNIEnv& env = jni->getEnv();
    const JavaLocalRef tag = Jni::toBytes(env, language);
    const JavaLocalRef answer = jni->callObject(calendarMethod, {{.l = tag.get()}});
    if (answer.get() == nullptr) {
        throw core::ContractError(HAYLEN_RESULT_FAILED, std::format("Android could not read the calendar of the language \"{}\". The log of the system shows why.", language));
    }

    const std::vector<std::int32_t> facts = Jni::toInts(env, static_cast<jintArray>(answer.get()));
    return {.firstDay = static_cast<Client::Weekday>(facts.at(0)), .hourCycle = facts.at(1) == 1 ? Client::HourCycle::H23 : Client::HourCycle::H12};
}

std::string_view Formatter::getMonthName(std::string_view language, std::int32_t month, Client::Width width) {
    localization::FormatterRules::checkMonth(month);
    JNIEnv& env = jni->getEnv();
    const JavaLocalRef tag = Jni::toBytes(env, language);
    const jboolean wide = Jni::toBoolean(width == Client::Width::Long);
    return keep(jni->callText(monthMethod, {{.l = tag.get()}, {.i = month - 1}, {.z = wide}}), language);
}

std::string_view Formatter::getDayName(std::string_view language, Client::Weekday day, Client::Width width) {
    JNIEnv& env = jni->getEnv();
    const JavaLocalRef tag = Jni::toBytes(env, language);
    const auto index = static_cast<jint>(day);
    const jboolean wide = Jni::toBoolean(width == Client::Width::Long);
    return keep(jni->callText(dayMethod, {{.l = tag.get()}, {.i = index}, {.z = wide}}), language);
}

std::string_view Formatter::getDayPeriodName(std::string_view language, Client::DayPeriod period) {
    JNIEnv& env = jni->getEnv();
    const JavaLocalRef tag = Jni::toBytes(env, language);
    const auto index = static_cast<jint>(period);
    return keep(jni->callText(periodMethod, {{.l = tag.get()}, {.i = index}}), language);
}

std::string_view Formatter::keep(std::optional<std::string> text, std::string_view language) {
    if (!text) {
        throw core::ContractError(HAYLEN_RESULT_FAILED, std::format("Android could not format the text of the language \"{}\". The log of the system shows why.", language));
    }

    result = std::move(*text);
    return result;
}

} // namespace haylen::platform::android
