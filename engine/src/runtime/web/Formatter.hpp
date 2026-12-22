#pragma once

#include <cstdint>
#include <span>
#include <string>
#include <string_view>

#include "haylen/core/Json.hpp"
#include "haylen/localization/FormatterProvider.hpp"
#include "runtime/cldr/Formatter.hpp"

namespace haylen::platform::web {

// The formatter of the web, which writes numbers, dates and lists through the `Intl` of the browser that the `HaylenFormatter` of the runtime calls. A browser without the week of `Intl.Locale`, such as Firefox before 153, tells no first day of the week, which the formatter of the CLDR gives.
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
    // Sends a request to the runtime and returns its answer, or throws `core::ContractError` with the code and the message of the failure that the browser answered.
    [[nodiscard]] static core::Json ask(const core::Json& request);
    std::string_view keepText(const core::Json& request);

    std::string result;
    cldr::Formatter cldr;
};

} // namespace haylen::platform::web
