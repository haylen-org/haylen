#include <gtest/gtest.h>

#include <cstdint>
#include <span>

#include "haylen/debug/Counters.hpp"
#include "support/AllocationTracker.hpp"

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

// A reader counts every frame into the same counters, so a frame that counts the same names allocates nothing.
TEST(CountersTest, CountsAgainAfterAClearWithoutAllocating) {
    Counters counters;
    counters.add("passes", "Passes", 2);
    counters.add("drawCalls", "Draw calls", 9);
    counters.clear();
    EXPECT_TRUE(counters.getCounters().empty());

    const test::AllocationTracker tracker;
    counters.add("passes", "Passes", 1);
    counters.add("drawCalls", "Draw calls", 5);
    EXPECT_EQ(tracker.getTotal(), 0U);
    EXPECT_EQ(counters.get("drawCalls"), std::uint64_t{5});
}

} // namespace haylen::debug
