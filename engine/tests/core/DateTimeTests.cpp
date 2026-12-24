#include <gtest/gtest.h>

#include <chrono>
#include <stdexcept>
#include <string>

#include "haylen/core/DateTime.hpp"

namespace haylen::core {

TEST(DateTimeTest, ReadsAndWritesOneMomentInEveryForm) {
    const DateTime moment = DateTime::parse("2026-06-21T09:30:05.250-03:00");
    EXPECT_EQ(moment.toIso(), "2026-06-21T12:30:05.250Z");
    EXPECT_EQ(moment.toIso(-180), "2026-06-21T09:30:05.250-03:00");
    EXPECT_EQ(moment.format("%Y-%m-%d %H:%M"), "2026-06-21 12:30");
    EXPECT_EQ(DateTime::parse("2026-06-21"), DateTime::fromFields({.year = 2026, .month = 6, .day = 21}));

    const DateTime::Fields fields = moment.getFields(-180);
    EXPECT_EQ(fields.hour, 9);
    EXPECT_EQ(fields.millis, 250);
    EXPECT_EQ(fields.weekday, 7);
    EXPECT_EQ(fields.yearDay, 172);
    EXPECT_EQ(DateTime::fromFields(fields), moment);

    EXPECT_EQ(DateTime::fromMillis(moment.getMillis()), moment);
    EXPECT_EQ(DateTime::fromTime(moment.getTime() + std::chrono::microseconds(900)), moment);
    EXPECT_EQ(DateTime::fromSeconds(moment.getSeconds()).toIso(), "2026-06-21T12:30:05Z");
    EXPECT_EQ(DateTime::fromMillis(-1).getSeconds(), -1);
    EXPECT_EQ(DateTime().toIso(), "1970-01-01T00:00:00Z");
}

TEST(DateTimeTest, CountsOnTheCalendar) {
    const DateTime end = DateTime::parse("2028-01-31T10:00:00Z");
    EXPECT_EQ(end.add({.months = 1}).toIso(), "2028-02-29T10:00:00Z");
    EXPECT_EQ(end.subtract({.weeks = 1, .hours = 11}).toIso(), "2028-01-23T23:00:00Z");
    EXPECT_TRUE(end.isLeapYear());
    EXPECT_EQ(end.getDaysInMonth(), 31);

    const DateTime start = DateTime::parse("2027-12-30T12:00:00Z");
    EXPECT_LT(start, end);
    EXPECT_EQ(end.since(start, DateTime::Unit::Day), 31);
    EXPECT_EQ(start.since(end, DateTime::Unit::Month), -1);
    EXPECT_EQ(end.startOf(DateTime::Unit::Year).toIso(), "2028-01-01T00:00:00Z");
    EXPECT_EQ(start.startOf(DateTime::Unit::Week).toIso(), "2027-12-27T00:00:00Z");
    EXPECT_EQ(start.endOf(DateTime::Unit::Minute).toIso(), "2027-12-30T12:00:59.999Z");
}

TEST(DateTimeTest, RefusesWhatNamesNoMoment) {
    for (const char* text : {"", "yesterday", "2026-02-30", "2026-06-21T24:00:00", "2026-06-21T10:00:00+24:00"}) {
        EXPECT_THROW(static_cast<void>(DateTime::parse(text)), std::runtime_error) << text;
    }

    EXPECT_THROW(static_cast<void>(DateTime::fromFields({.year = 2026, .month = 2, .day = 29})), std::runtime_error);
    EXPECT_THROW(static_cast<void>(DateTime::parse("9999-12-31").add({.days = 1})), std::runtime_error);
    EXPECT_THROW(static_cast<void>(DateTime().toIso(1440)), std::runtime_error);
}

} // namespace haylen::core
