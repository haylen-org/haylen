#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>
#include <cstdint>

#include "runtime/FrameTimer.hpp"

namespace haylen::platform {

class FrameTimerTest : public ::testing::Test {
  protected:
    static constexpr std::uint64_t kMillisecond = 1'000'000;

    // Plays frames of the seconds, each woken up to half a millisecond early or late, and returns how far the clock of the app was from the real one at most.
    static double playUneven(FrameTimer& timer, double seconds, double refreshRate, int frames) {
        double real = 1.0;
        double app = timer.next(static_cast<std::uint64_t>(real * 1.0e9), refreshRate);
        const double first = app;
        double farthest = 0.0;
        for (int frame = 1; frame <= frames; ++frame) {
            real = 1.0 + (frame * seconds);
            const double woken = real + (0.0005 * std::sin(frame * 2.4));
            app += timer.next(static_cast<std::uint64_t>(woken * 1.0e9), refreshRate);
            farthest = std::max(farthest, std::abs((app - first) - (real - 1.0)));
        }

        return farthest;
    }
};

TEST_F(FrameTimerTest, SmoothsFramesThatTheDisplayPaces) {
    FrameTimer timer;
    std::uint64_t now = 1000 * kMillisecond;
    EXPECT_DOUBLE_EQ(timer.next(now, 0.0), 1.0 / 60.0);

    now += 17 * kMillisecond;
    const double first = timer.next(now, 0.0);
    now += 16 * kMillisecond;
    const double second = timer.next(now, 0.0);
    EXPECT_GT(first, 0.016);
    EXPECT_LT(first, 0.0171);
    EXPECT_GT(second, 0.016);
    EXPECT_LT(second, first);
}

TEST_F(FrameTimerTest, StartsAgainFromAFrameThatTakesClearlyLonger) {
    FrameTimer timer;
    std::uint64_t now = kMillisecond;
    static_cast<void>(timer.next(now, 0.0));
    now += 16 * kMillisecond;
    static_cast<void>(timer.next(now, 0.0));
    now += 33 * kMillisecond;
    EXPECT_DOUBLE_EQ(timer.next(now, 0.0), 0.033);
}

TEST_F(FrameTimerTest, LimitsAFrameThatTookVeryLong) {
    FrameTimer timer;
    static_cast<void>(timer.next(kMillisecond, 0.0));
    EXPECT_DOUBLE_EQ(timer.next(kMillisecond + 2000 * kMillisecond, 0.0), 0.1);
}

TEST_F(FrameTimerTest, GivesEveryFrameTheWholeRefreshesOfItsDisplay) {
    for (const int refreshes : {1, 2, 4}) {
        FrameTimer timer;
        const double seconds = refreshes / 120.0;
        std::uint64_t now = 1000 * kMillisecond;
        static_cast<void>(timer.next(now, 120.0));
        static_cast<void>(timer.next(now += static_cast<std::uint64_t>(seconds * 1.0e9), 120.0));

        const std::uint64_t start = now;
        for (int frame = 1; frame <= 500; ++frame) {
            const double woken = (frame * seconds) + (0.0005 * std::sin(frame * 2.4));
            EXPECT_DOUBLE_EQ(timer.next(start + static_cast<std::uint64_t>(woken * 1.0e9), 120.0), seconds) << refreshes << " refreshes, frame " << frame;
        }
    }
}

TEST_F(FrameTimerTest, KeepsTheClockOfTheAppWithTheRealOneOnADisplayThatRefreshesAtAnotherRateThanItSays) {
    for (const double seconds : {1.0 / 59.94, 1.0 / 60.4, 1.0 / 57.0, 1.0 / 90.0}) {
        FrameTimer timer;
        EXPECT_LT(playUneven(timer, seconds, 60.0, 20000), 0.05) << seconds;
    }
}

} // namespace haylen::platform
