#include <gtest/gtest.h>

#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/core/ContractValues.hpp"
#import "runtime/apple/Formatter.hpp"

namespace haylen::platform::apple {

class AppleFormatterTest : public ::testing::Test {
  protected:
    using Client = localization::FormatterClient;

    [[nodiscard]] static Client::NumberOptions styled(Client::NumberStyle style, std::string_view currency = {}) {
        return {.style = style, .currency = currency, .grouping = true};
    }

    [[nodiscard]] std::string list(const std::vector<std::string_view>& items, Client::ListType type) {
        std::vector<HaylenString> texts;
        for (const std::string_view item : items) {
            texts.push_back(core::ContractValues::toC(item));
        }

        return std::string(formatter.formatList("en", texts, type));
    }

    Formatter formatter;
};

// Foundation writes the numbers, the amounts and the lists joined with "and", and the formatter of the CLDR the compact numbers and the lists joined with "or".
TEST_F(AppleFormatterTest, WritesNumbersAndListsThroughFoundation) {
    EXPECT_EQ(formatter.formatNumber("en", 1234.5, styled(Client::NumberStyle::Decimal)), "1,234.5");
    EXPECT_EQ(formatter.formatNumber("en", -1234.5, styled(Client::NumberStyle::Decimal)), "-1,234.5");
    EXPECT_EQ(formatter.formatNumber("en", -0.0001, styled(Client::NumberStyle::Decimal)), "0");
    EXPECT_EQ(formatter.formatNumber("es", 1234, styled(Client::NumberStyle::Decimal)), "1234");
    EXPECT_EQ(formatter.formatNumber("es", 12345, styled(Client::NumberStyle::Decimal)), "12.345");
    EXPECT_EQ(formatter.formatNumber("de", 0.25, styled(Client::NumberStyle::Percent)), "25\u00A0%");
    EXPECT_EQ(formatter.formatNumber("en", 1235.4, styled(Client::NumberStyle::Currency, "JPY")), "¥1,235");
    EXPECT_EQ(formatter.formatNumber("en", 1234, styled(Client::NumberStyle::Compact)), "1.2K");
    EXPECT_EQ(list({"apples", "pears", "plums"}, Client::ListType::And), "apples, pears, and plums");
    EXPECT_EQ(list({"red", "blue"}, Client::ListType::Or), "red or blue");
}

// A tie rounds away from zero, and the digits that count are the ones that people read, although the nearest binary number of 1.005 lies below it.
TEST_F(AppleFormatterTest, RoundsTiesAwayFromZeroByTheDigitsThatPeopleRead) {
    Client::NumberOptions whole = styled(Client::NumberStyle::Decimal);
    whole.hasMaximumFractionDigits = true;
    whole.maximumFractionDigits = 0;
    Client::NumberOptions cents = styled(Client::NumberStyle::Decimal);
    cents.hasMaximumFractionDigits = true;
    cents.maximumFractionDigits = 2;
    EXPECT_EQ(formatter.formatNumber("en", 2.5, whole), "3");
    EXPECT_EQ(formatter.formatNumber("en", -2.5, whole), "-3");
    EXPECT_EQ(formatter.formatNumber("en", 1.005, cents), "1.01");
    EXPECT_EQ(formatter.formatNumber("en", 0.285, styled(Client::NumberStyle::Percent)), "29%");
    EXPECT_EQ(formatter.formatNumber("en", 2.675, styled(Client::NumberStyle::Currency, "USD")), "$2.68");
    EXPECT_EQ(formatter.formatNumber("en", 1250, styled(Client::NumberStyle::Compact)), "1.3K");
}

TEST_F(AppleFormatterTest, WritesDatesAndTellsTheCalendarThroughFoundation) {
    constexpr std::int64_t kMoment = 1791900300;
    const Client::DateOptions options{.parts = Client::DateParts::Date, .date = Client::DateStyle::Medium, .timeZone = Client::TimeZone::Offset, .offsetSeconds = 0};
    EXPECT_EQ(formatter.formatDate("en", kMoment, options), "Oct 13, 2026");
    EXPECT_EQ(formatter.getCalendar("de").firstDay, Client::Weekday::Monday);
    EXPECT_EQ(formatter.getCalendar("de").hourCycle, Client::HourCycle::H23);
    EXPECT_EQ(formatter.getCalendar("en").hourCycle, Client::HourCycle::H12);
    EXPECT_EQ(formatter.getMonthName("en", 2, Client::Width::Long), "February");
    EXPECT_EQ(formatter.getDayName("fr", Client::Weekday::Friday, Client::Width::Long), "vendredi");
    EXPECT_EQ(formatter.getDayPeriodName("en", Client::DayPeriod::Pm), "PM");
}

} // namespace haylen::platform::apple
