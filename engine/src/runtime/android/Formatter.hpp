#pragma once

#include <cstdint>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>

#include "haylen/localization/FormatterProvider.hpp"
#include "runtime/android/Jni.hpp"
#include "runtime/cldr/Formatter.hpp"

namespace haylen::platform::android {

// The formatter of Android, which writes numbers, dates and lists through the ICU of the system that `dev.haylen.HaylenFormatter` calls. Android joins lists with "or" from Android 13 and groups the digits as a language that writes 1234 whole does from Android 12, so the formatter of the CLDR writes both on an older one, and the compact numbers of the languages that it has, whose rounding ICU lets nobody choose.
class Formatter final : public localization::FormatterProvider {
  public:
    using Client = localization::FormatterClient;

    explicit Formatter(std::shared_ptr<Jni> value);

    [[nodiscard]] std::string_view formatNumber(std::string_view language, double value, const Client::NumberOptions& options) override;
    [[nodiscard]] std::string_view formatDate(std::string_view language, std::int64_t seconds, const Client::DateOptions& options) override;
    [[nodiscard]] std::string_view formatList(std::string_view language, std::span<const HaylenString> items, Client::ListType type) override;
    [[nodiscard]] Client::Calendar getCalendar(std::string_view language) override;
    [[nodiscard]] std::string_view getMonthName(std::string_view language, std::int32_t month, Client::Width width) override;
    [[nodiscard]] std::string_view getDayName(std::string_view language, Client::Weekday day, Client::Width width) override;
    [[nodiscard]] std::string_view getDayPeriodName(std::string_view language, Client::DayPeriod period) override;

  private:
    // Keeps the text that Java answered, or throws `core::ContractError` when Java failed, whose stack the log of the system shows.
    std::string_view keep(std::optional<std::string> text, std::string_view language);

    std::shared_ptr<Jni> jni;
    Jni::Method numberMethod;
    Jni::Method dateMethod;
    Jni::Method listMethod;
    Jni::Method calendarMethod;
    Jni::Method monthMethod;
    Jni::Method dayMethod;
    Jni::Method periodMethod;
    bool joinsWithOr = false;
    bool choosesGroupingDigits = false;
    cldr::Formatter cldr;
    std::string result;
};

} // namespace haylen::platform::android
