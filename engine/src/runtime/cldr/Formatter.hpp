#pragma once

#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>

#include "haylen/localization/Calendar.hpp"
#include "haylen/localization/FormatterProvider.hpp"
#include "runtime/cldr/Decimal.hpp"
#include "runtime/cldr/Locales.hpp"
#include "runtime/cldr/NumberPattern.hpp"

namespace haylen::platform::cldr {

// The formatter of the CLDR, which writes numbers, dates and lists by the data of the CLDR that the engine carries. It is the whole formatter of the headless platform, so the tests of every machine write the same text, and of Linux, whose system has no formatter, and it writes what the formatter of another system lacks, such as the compact numbers of Apple platforms. It reads the data the first time something is formatted.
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

    // Whether the data holds the language or a locale that it stands for, whose texts would otherwise be those of English.
    [[nodiscard]] bool hasLanguage(std::string_view language);

    // The digits that a number needs before its first group mark to take one, which are 2 in a language that writes 1234 whole and groups from 10 000 up, such as Spanish.
    [[nodiscard]] int getMinimumGroupingDigits(std::string_view language);

  private:
    // The fraction digits that a number shows, from the options or, where they give -1, from its pattern.
    struct Digits {
        int minimum = 0;
        int maximum = 0;
    };

    // A number that a compact scale divides, rounded to the digits it shows, and the number that the rounded one stands for.
    struct Compacted {
        Decimal rounded;
        Decimal reached;
        Digits digits;
    };

    [[nodiscard]] Locales& getLocales();
    [[nodiscard]] const Locale& findLocale(std::string_view language);
    [[nodiscard]] static std::string writeCompact(std::string_view language, const Locale& locale, double value, const Client::NumberOptions& options);
    [[nodiscard]] static const Locale::Compact* findScale(const Locale& locale, const Decimal& number);
    [[nodiscard]] static Compacted compact(const Locale::Compact* scale, const Decimal& number, const Client::NumberOptions& options);
    [[nodiscard]] static Digits chooseDigits(const Client::NumberOptions& options, Digits fallback);
    [[nodiscard]] static std::string substitute(std::string_view pattern, std::string_view first, std::string_view second);
    [[nodiscard]] static localization::Calendar::Fields toFields(std::int64_t seconds, const Client::DateOptions& options);

    std::optional<Locales> locales;
    std::string result;
};

} // namespace haylen::platform::cldr
