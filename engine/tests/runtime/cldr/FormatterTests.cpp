#include <gtest/gtest.h>

#include <cstdint>
#include <limits>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/core/ContractError.hpp"
#include "haylen/core/ContractValues.hpp"
#include "runtime/cldr/Formatter.hpp"

namespace haylen::platform::cldr {

class CldrFormatterTest : public ::testing::Test {
  protected:
    using Client = localization::FormatterClient;

    // The 13th of October of 2026 at 14:05 in UTC, a Tuesday.
    static constexpr std::int64_t kMoment = 1791900300;

    // The options of a number whose fraction digits its style decides.
    [[nodiscard]] static Client::NumberOptions styled(Client::NumberStyle style, std::string_view currency = {}) {
        return {.style = style, .currency = currency, .grouping = true};
    }

    [[nodiscard]] std::string number(std::string_view language, double value, const Client::NumberOptions& options) {
        return std::string(formatter.formatNumber(language, value, options));
    }

    [[nodiscard]] std::string date(std::string_view language, Client::DateParts parts, Client::DateStyle style = Client::DateStyle::Medium) {
        return std::string(formatter.formatDate(language, kMoment, {.parts = parts, .date = style, .timeZone = Client::TimeZone::Offset, .offsetSeconds = 0}));
    }

    [[nodiscard]] std::string list(std::string_view language, const std::vector<std::string_view>& items, Client::ListType type) {
        std::vector<HaylenString> texts;
        for (const std::string_view item : items) {
            texts.push_back(core::ContractValues::toC(item));
        }

        return std::string(formatter.formatList(language, texts, type));
    }

    Formatter formatter;
};

TEST_F(CldrFormatterTest, WritesNumbersWithTheMarksOfALanguage) {
    const Client::NumberOptions decimal = styled(Client::NumberStyle::Decimal);
    EXPECT_EQ(number("en", 1234567.5, decimal), "1,234,567.5");
    EXPECT_EQ(number("de", 1234567.5, decimal), "1.234.567,5");
    EXPECT_EQ(number("fr", 1234567.5, decimal), "1\u202F234\u202F567,5");
    EXPECT_EQ(number("hi", 12345678, decimal), "1,23,45,678");
    EXPECT_EQ(number("en", -1234.5, decimal), "-1,234.5");
    EXPECT_EQ(number("en", -0.0001, decimal), "0");

    Client::NumberOptions digits = decimal;
    digits.hasMaximumFractionDigits = true;
    digits.maximumFractionDigits = 2;
    EXPECT_EQ(number("en", 3.14159, digits), "3.14");
    digits = decimal;
    digits.hasMinimumFractionDigits = true;
    digits.minimumFractionDigits = 2;
    EXPECT_EQ(number("en", 3, digits), "3.00");
    digits = decimal;
    digits.grouping = false;
    EXPECT_EQ(number("en", 1234, digits), "1234");
}

TEST_F(CldrFormatterTest, WritesPercentagesAndAmountsOfCurrencies) {
    EXPECT_EQ(number("en", 0.25, styled(Client::NumberStyle::Percent)), "25%");
    EXPECT_EQ(number("de", 0.25, styled(Client::NumberStyle::Percent)), "25\u00A0%");
    EXPECT_EQ(number("tr", 0.25, styled(Client::NumberStyle::Percent)), "%25");
    EXPECT_EQ(number("en", 1234.5, styled(Client::NumberStyle::Currency, "EUR")), "€1,234.50");
    EXPECT_EQ(number("de", 1234.5, styled(Client::NumberStyle::Currency, "EUR")), "1.234,50\u00A0€");
    EXPECT_EQ(number("en", 1235.4, styled(Client::NumberStyle::Currency, "JPY")), "¥1,235");
    EXPECT_EQ(number("en", 10, styled(Client::NumberStyle::Currency, "XYZ")), "XYZ\u00A010.00");
}

TEST_F(CldrFormatterTest, WritesCompactNumbersThatRoundIntoTheNextScale) {
    const Client::NumberOptions compact = styled(Client::NumberStyle::Compact);
    EXPECT_EQ(number("en", 1234, compact), "1.2K");
    EXPECT_EQ(number("en", 12345, compact), "12K");
    EXPECT_EQ(number("en", 999950, compact), "1M");
    EXPECT_EQ(number("en", 950, compact), "950");
    EXPECT_EQ(number("en", -1500000, compact), "-1.5M");
    EXPECT_EQ(number("ja", 12345, compact), "1.2万");
    EXPECT_EQ(number("de", 2500000, compact), "2,5\u00A0Mio.");
    EXPECT_EQ(number("de", 1234, compact), "1234");
}

// A tie rounds away from zero, and the digits that count are the ones that people read, although the nearest binary number of 1.005 lies below it.
TEST_F(CldrFormatterTest, RoundsTiesAwayFromZeroByTheDigitsThatPeopleRead) {
    Client::NumberOptions whole = styled(Client::NumberStyle::Decimal);
    whole.hasMaximumFractionDigits = true;
    whole.maximumFractionDigits = 0;
    Client::NumberOptions cents = styled(Client::NumberStyle::Decimal);
    cents.hasMaximumFractionDigits = true;
    cents.maximumFractionDigits = 2;
    EXPECT_EQ(number("en", 2.5, whole), "3");
    EXPECT_EQ(number("en", -2.5, whole), "-3");
    EXPECT_EQ(number("en", 1.005, cents), "1.01");
    EXPECT_EQ(number("en", 0.285, styled(Client::NumberStyle::Percent)), "29%");
    EXPECT_EQ(number("en", 2.675, styled(Client::NumberStyle::Currency, "USD")), "$2.68");
    EXPECT_EQ(number("en", 9.995, cents), "10");
    EXPECT_EQ(number("en", 0.004, cents), "0");
    EXPECT_EQ(number("en", 0.005, cents), "0.01");
    EXPECT_EQ(number("en", 1e21, whole), "1,000,000,000,000,000,000,000");
    EXPECT_EQ(number("en", 1250, styled(Client::NumberStyle::Compact)), "1.3K");
}

TEST_F(CldrFormatterTest, RefusesNumbersAndDigitsThatNoFormatterWrites) {
    Client::NumberOptions crossed = styled(Client::NumberStyle::Decimal);
    crossed.hasMinimumFractionDigits = true;
    crossed.minimumFractionDigits = 3;
    crossed.hasMaximumFractionDigits = true;
    crossed.maximumFractionDigits = 1;
    EXPECT_THROW(static_cast<void>(number("en", std::numeric_limits<double>::infinity(), styled(Client::NumberStyle::Decimal))), core::ContractError);
    EXPECT_THROW(static_cast<void>(number("en", 1, crossed)), core::ContractError);
    EXPECT_THROW(static_cast<void>(number("en", 1, styled(Client::NumberStyle::Currency, "euro"))), core::ContractError);
}

TEST_F(CldrFormatterTest, WritesDatesAndTimesInTheStylesOfALanguage) {
    EXPECT_EQ(date("en", Client::DateParts::Date, Client::DateStyle::Short), "10/13/26");
    EXPECT_EQ(date("en", Client::DateParts::Date), "Oct 13, 2026");
    EXPECT_EQ(date("en", Client::DateParts::DateAndTime, Client::DateStyle::Full), "Tuesday, October 13, 2026, 2:05\u202FPM");
    EXPECT_EQ(date("en-GB", Client::DateParts::DateAndTime, Client::DateStyle::Long), "13 October 2026, 14:05");
    EXPECT_EQ(date("de", Client::DateParts::Date, Client::DateStyle::Full), "Dienstag, 13. Oktober 2026");
    EXPECT_EQ(date("pt-BR", Client::DateParts::Date, Client::DateStyle::Long), "13 de outubro de 2026");
    EXPECT_EQ(date("ru", Client::DateParts::Date, Client::DateStyle::Long), "13 октября 2026\u202Fг.");
    EXPECT_EQ(date("ja", Client::DateParts::Date, Client::DateStyle::Long), "2026年10月13日");
    EXPECT_EQ(date("en", Client::DateParts::Date, Client::DateStyle::Month), "October 2026");
    EXPECT_EQ(date("ja", Client::DateParts::Date, Client::DateStyle::Month), "2026年10月");
    EXPECT_EQ(date("ru", Client::DateParts::Date, Client::DateStyle::Month), "октябрь 2026\u202Fг.");
    EXPECT_EQ(date("ko", Client::DateParts::Time), "오후 2:05");
    EXPECT_EQ(date("ar", Client::DateParts::Date, Client::DateStyle::Long), "13 أكتوبر 2026");

    const std::string shifted(formatter.formatDate("de", kMoment, {.parts = Client::DateParts::Time, .date = Client::DateStyle::Short, .timeZone = Client::TimeZone::Offset, .offsetSeconds = -18000}));
    EXPECT_EQ(shifted, "09:05");
    EXPECT_THROW(static_cast<void>(formatter.formatDate("en", kMoment, {.parts = Client::DateParts::Time, .date = Client::DateStyle::Short, .timeZone = Client::TimeZone::Offset, .offsetSeconds = 70000})), core::ContractError);
}

TEST_F(CldrFormatterTest, JoinsItemsInALanguage) {
    EXPECT_EQ(list("en", {"apples", "pears", "plums"}, Client::ListType::And), "apples, pears, and plums");
    EXPECT_EQ(list("en-GB", {"apples", "pears", "plums"}, Client::ListType::And), "apples, pears and plums");
    EXPECT_EQ(list("en", {"red", "blue"}, Client::ListType::Or), "red or blue");
    EXPECT_EQ(list("es", {"apples", "pears", "plums", "figs"}, Client::ListType::Or), "apples, pears, plums o figs");
    EXPECT_EQ(list("ja", {"apples", "pears", "plums"}, Client::ListType::And), "apples、pears、plums");
    EXPECT_EQ(list("en", {"one"}, Client::ListType::And), "one");
    EXPECT_EQ(list("en", {}, Client::ListType::And), "");
}

// A language that no locale and no alias names finds its locale by its tag without its last subtags, down to English.
TEST_F(CldrFormatterTest, TellsTheCalendarAndTheNamesOfALanguage) {
    EXPECT_EQ(formatter.getCalendar("en").firstDay, Client::Weekday::Sunday);
    EXPECT_EQ(formatter.getCalendar("en-GB").firstDay, Client::Weekday::Monday);
    EXPECT_EQ(formatter.getCalendar("de-AT-1996").firstDay, Client::Weekday::Monday);
    EXPECT_EQ(formatter.getCalendar("ar").firstDay, Client::Weekday::Saturday);
    EXPECT_EQ(formatter.getCalendar("pt-BR").firstDay, Client::Weekday::Sunday);
    EXPECT_EQ(formatter.getCalendar("xx").firstDay, Client::Weekday::Sunday);
    EXPECT_TRUE(formatter.hasLanguage("de-AT-1996"));
    EXPECT_TRUE(formatter.hasLanguage("zh-TW"));
    EXPECT_FALSE(formatter.hasLanguage("xx"));
    EXPECT_EQ(formatter.getCalendar("en").hourCycle, Client::HourCycle::H12);
    EXPECT_EQ(formatter.getCalendar("de").hourCycle, Client::HourCycle::H23);

    EXPECT_EQ(formatter.getDayName("en", Client::Weekday::Monday, Client::Width::Short), "Mon");
    EXPECT_EQ(formatter.getDayName("de", Client::Weekday::Sunday, Client::Width::Short), "So");
    EXPECT_EQ(formatter.getDayName("fr", Client::Weekday::Friday, Client::Width::Long), "vendredi");
    EXPECT_EQ(formatter.getMonthName("en", 2, Client::Width::Long), "February");
    EXPECT_EQ(formatter.getMonthName("en", 12, Client::Width::Short), "Dec");
    EXPECT_EQ(formatter.getDayPeriodName("en", Client::DayPeriod::Pm), "PM");
    EXPECT_THROW(static_cast<void>(formatter.getMonthName("en", 13, Client::Width::Long)), core::ContractError);
}

} // namespace haylen::platform::cldr
