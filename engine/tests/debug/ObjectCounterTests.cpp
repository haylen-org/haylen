#include <gtest/gtest.h>

#include <cstddef>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/core/Connection.hpp"
#include "haylen/debug/ObjectCounter.hpp"
#include "haylen/debug/TrackedCount.hpp"
#include "haylen/debug/TrackedObject.hpp"

namespace haylen::debug {

class ObjectCounterTest : public ::testing::Test {
  protected:
    // Reads a counter the way the statistics do, as zero before its first object.
    [[nodiscard]] static ObjectCounter::Snapshot counted(std::string_view name) {
        return ObjectCounter::find(name).value_or(ObjectCounter::Snapshot{});
    }
};

TEST_F(ObjectCounterTest, CountsTrackedObjectsAndTheirMemory) {
    ObjectCounter counter("StatsTests.Thing", ObjectCounter::Kind::Native);
    {
        TrackedObject first(counter);
        first.setBytes(100);
        const TrackedObject copy(first);
        TrackedObject assigned(counter);
        assigned = first;
        EXPECT_EQ(counted("StatsTests.Thing").alive, 3U);
        EXPECT_EQ(counted("StatsTests.Thing").bytes, 100);
        first.setBytes(40);
        EXPECT_EQ(counted("StatsTests.Thing").bytes, 40);
    }

    const ObjectCounter::Snapshot after = counted("StatsTests.Thing");
    EXPECT_EQ(after.created, 3U);
    EXPECT_EQ(after.destroyed, 3U);
    EXPECT_EQ(after.alive, 0U);
    EXPECT_EQ(after.bytes, 0);

    {
        TrackedCount held(counter);
        held.set(10);
        held.set(4);
        const TrackedCount copy(held);
        EXPECT_EQ(counted("StatsTests.Thing").alive, 8U);
    }

    EXPECT_EQ(counted("StatsTests.Thing").created, 17U);
    EXPECT_EQ(counted("StatsTests.Thing").alive, 0U);
    EXPECT_FALSE(ObjectCounter::find("StatsTests.Missing").has_value());

    std::vector<std::string> seen;
    // clang-format off
    core::Connection observer = ObjectCounter::addObserver([&seen](std::string_view name, bool created, std::size_t count) {
        if (name == "StatsTests.Thing") {
            seen.push_back((created ? "+" : "-") + std::to_string(count));
        }
    });
    // clang-format on
    // An observer that leaves, such as the one of an embedded app that ended, takes no other along.
    ObjectCounter::addObserver([](std::string_view, bool, std::size_t) {}).disconnect();
    EXPECT_TRUE(ObjectCounter::isObserved());
    { const TrackedObject observed(counter); }
    observer.disconnect();
    EXPECT_FALSE(ObjectCounter::isObserved());
    { const TrackedObject unobserved(counter); }
    EXPECT_EQ(seen, (std::vector<std::string>{"+1", "-1"}));
}

} // namespace haylen::debug
