#include <gtest/gtest.h>

#include <cstdint>
#include <limits>
#include <stdexcept>
#include <vector>

#include "haylen/localization/Calendar.hpp"

namespace haylen::localization {

TEST(CalendarTest, CountsTheDaysOfMonthsAndFindsTheirWeekdays) {
    EXPECT_EQ(Calendar::getDaysInMonth(2024, 2), 29);
    EXPECT_EQ(Calendar::getDaysInMonth(1900, 2), 28);
    EXPECT_EQ(Calendar::getDaysInMonth(2000, 2), 29);
    EXPECT_EQ(Calendar::getDaysInMonth(2026, 4), 30);
    EXPECT_EQ(Calendar::getWeekday(1970, 1, 1), FormatterClient::Weekday::Thursday);
    EXPECT_EQ(Calendar::getWeekday(2026, 12, 20), FormatterClient::Weekday::Sunday);
    EXPECT_EQ(Calendar::getWeekday(2000, 2, 29), FormatterClient::Weekday::Tuesday);
    EXPECT_EQ(Calendar::getWeekday(1600, 3, 1), FormatterClient::Weekday::Wednesday);
    EXPECT_THROW(static_cast<void>(Calendar::getWeekday(2026, 2, 29)), std::invalid_argument);
    EXPECT_THROW(static_cast<void>(Calendar::getDaysInMonth(2026, 13)), std::invalid_argument);
}

TEST(CalendarTest, SplitsAMomentIntoTheFieldsOfAnOffset) {
    const Calendar::Fields before = Calendar::toFields(-3600, 0);
    const std::vector<std::int64_t> fields{before.year, before.month, before.day, before.hour, static_cast<std::int64_t>(before.weekday)};
    EXPECT_EQ(fields, (std::vector<std::int64_t>{1969, 12, 31, 23, 3}));
    EXPECT_EQ(Calendar::toFields(1791900300, -18000).hour, 9);
    EXPECT_EQ(Calendar::toFields(1791900300, 19800).minute, 35);
    EXPECT_THROW(static_cast<void>(Calendar::toFields(std::numeric_limits<std::int64_t>::max(), 60)), std::invalid_argument);
}

} // namespace haylen::localization
