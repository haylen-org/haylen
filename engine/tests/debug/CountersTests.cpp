#include <gtest/gtest.h>

#include <cstdint>
#include <span>

#include "haylen/debug/Counters.hpp"

namespace haylen::debug {

TEST(CountersTest, AddsTheCountersOfOneNameAndKeepsTheOrderAndLabelOfTheFirst) {
    Counters counters;
    counters.add("drawCalls", "Draw calls", 3);
    counters.add("sprites", "Sprites", 0);
    counters.add("drawCalls", "Calls", 4);

    const std::span<const Counters::Counter> listed = counters.getCounters();
    ASSERT_EQ(listed.size(), 2U);
    EXPECT_EQ(listed[0].name, "drawCalls");
    EXPECT_EQ(listed[0].label, "Draw calls");
    EXPECT_EQ(listed[0].value, 7U);
    EXPECT_EQ(listed[1].name, "sprites");
    EXPECT_EQ(listed[1].value, 0U);
    EXPECT_EQ(counters.get("drawCalls"), 7U);
    EXPECT_EQ(counters.get("meshes"), 0U);
}

} // namespace haylen::debug
