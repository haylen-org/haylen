#include <gtest/gtest.h>

#include <chrono>

#include "runtime/server/TickClock.hpp"

namespace haylen::platform::server {

using std::chrono::milliseconds;

class TickClockTest : public ::testing::Test {
  protected:
    TickClock::Time start{std::chrono::seconds(100)};
    TickClock clock{start};
};

TEST_F(TickClockTest, CatchesUpAfterAShortPause) {
    const TickClock::Tick paused = clock.end(start + milliseconds(300), milliseconds(100));
    EXPECT_TRUE(paused.late);
    EXPECT_EQ(paused.skipped, 0);
    EXPECT_EQ(clock.getNext(), start + milliseconds(100));

    EXPECT_FALSE(clock.end(start + milliseconds(150), milliseconds(100)).late);
    EXPECT_EQ(clock.getNext(), start + milliseconds(200));
}

TEST_F(TickClockTest, DropsOnlyTheWholeTicksThatALongPauseMissed) {
    EXPECT_EQ(clock.end(start + milliseconds(560), milliseconds(100)).skipped, 4);
    EXPECT_EQ(clock.getNext(), start + milliseconds(500));

    // A tick longer than the time to catch up loses nothing either.
    TickClock slow{start};
    EXPECT_EQ(slow.end(start + milliseconds(800), milliseconds(500)).skipped, 0);
    EXPECT_EQ(slow.getNext(), start + milliseconds(500));
}

} // namespace haylen::platform::server
