#include <gtest/gtest.h>

#include <stdexcept>

#include "haylen/localization/Calendar.hpp"

namespace haylen::localization {

TEST(CalendarTest, StartsTheWeekOnTheFirstDayOfEachLanguage) {
    EXPECT_EQ(Calendar::getFirstDay("en"), Calendar::Weekday::Sunday);
    EXPECT_EQ(Calendar::getFirstDay("en-GB"), Calendar::Weekday::Monday);
    EXPECT_EQ(Calendar::getFirstDay("de"), Calendar::Weekday::Monday);
    EXPECT_EQ(Calendar::getFirstDay("ar"), Calendar::Weekday::Saturday);
    EXPECT_EQ(Calendar::getFirstDay("pt-BR"), Calendar::Weekday::Sunday);
    EXPECT_EQ(Calendar::getFirstDay("xx"), Calendar::Weekday::Sunday);
}

TEST(CalendarTest, NamesTheDaysMonthsAndPeriodsOfEachLanguage) {
    EXPECT_EQ(Calendar::getDayName("en", Calendar::Weekday::Monday, Calendar::Width::Short), "Mon");
    EXPECT_EQ(Calendar::getDayName("de", Calendar::Weekday::Sunday, Calendar::Width::Short), "So.");
    EXPECT_EQ(Calendar::getDayName("fr", Calendar::Weekday::Friday, Calendar::Width::Long), "vendredi");
    EXPECT_EQ(Calendar::getMonthName("en", 2, Calendar::Width::Long), "February");
    EXPECT_EQ(Calendar::getMonthName("en", 12, Calendar::Width::Short), "Dec");
    EXPECT_EQ(Calendar::getHourCycle("en"), Calendar::HourCycle::H12);
    EXPECT_EQ(Calendar::getHourCycle("de"), Calendar::HourCycle::H23);
    EXPECT_EQ(Calendar::getDayPeriodName("en", true), "PM");
    EXPECT_THROW((void)Calendar::getMonthName("en", 13, Calendar::Width::Long), std::invalid_argument);
}

TEST(CalendarTest, CountsTheDaysOfMonthsAndFindsTheirWeekdays) {
    EXPECT_EQ(Calendar::getDaysInMonth(2024, 2), 29);
    EXPECT_EQ(Calendar::getDaysInMonth(1900, 2), 28);
    EXPECT_EQ(Calendar::getDaysInMonth(2000, 2), 29);
    EXPECT_EQ(Calendar::getDaysInMonth(2026, 4), 30);
    EXPECT_EQ(Calendar::getWeekday(1970, 1, 1), Calendar::Weekday::Thursday);
    EXPECT_EQ(Calendar::getWeekday(2026, 12, 20), Calendar::Weekday::Sunday);
    EXPECT_EQ(Calendar::getWeekday(2000, 2, 29), Calendar::Weekday::Tuesday);
    EXPECT_EQ(Calendar::getWeekday(1600, 3, 1), Calendar::Weekday::Wednesday);
    EXPECT_THROW((void)Calendar::getWeekday(2026, 2, 29), std::invalid_argument);
}

} // namespace haylen::localization
