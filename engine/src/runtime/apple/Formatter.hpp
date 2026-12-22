#pragma once

#import <Foundation/Foundation.h>

#include <array>
#include <cstdint>
#include <span>
#include <string>
#include <string_view>

#include "haylen/localization/FormatterProvider.hpp"
#include "runtime/cldr/Formatter.hpp"

namespace haylen::platform::apple {

// The formatter of Apple platforms, which writes numbers, dates and lists through the formatters of Foundation in the Gregorian calendar. Foundation offers no compact numbers and no lists joined with "or" to Objective-C, so the formatter of the CLDR writes those.
class Formatter final : public localization::FormatterProvider {
  public:
    using Client = localization::FormatterClient;

    [[nodiscard]] std::string_view formatNumber(std::string_view language, double value, const Client::NumberOptions& options) override;
    [[nodiscard]] std::string_view formatDate(std::string_view language, std::int64_t seconds, const Client::DateOptions& options) override;
    [[nodiscard]] std::string_view formatList(std::string_view language, std::span<const HaylenString> items, Client::ListType type) override;
    [[nodiscard]] Client::Calendar getCalendar(std::string_view language) override;
    [[nodiscard]] std::string_view getMonthName(std::string_view language, std::int32_t month, Client::Width width) override;
    [[nodiscard]] std::string_view getDayName(std::string_view language, Client::Weekday day, Client::Width width) override;
    [[nodiscard]] std::string_view getDayPeriodName(std::string_view language, Client::DayPeriod period) override;

  private:
    static constexpr std::array<NSDateFormatterStyle, 4> kDateStyles{NSDateFormatterShortStyle, NSDateFormatterMediumStyle, NSDateFormatterLongStyle, NSDateFormatterFullStyle};

    // The locale of a language tag, whose currency is the given code where an amount needs it, so Foundation writes the amount with the symbol and the fraction digits of that currency.
    [[nodiscard]] static NSLocale* toLocale(std::string_view language, std::string_view currency);
    [[nodiscard]] static NSDateFormatter* makeDateFormatter(std::string_view language);

    cldr::Formatter cldr;
    std::string result;
};

} // namespace haylen::platform::apple
