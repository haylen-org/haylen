#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <iterator>
#include <numeric>
#include <random>
#include <span>
#include <sstream>
#include <string_view>
#include <vector>

#include "haylen/core/FrameClock.hpp"
#include "runtime/FrameTimer.hpp"
#include "support/TestFiles.hpp"
#include "support/TestPaths.hpp"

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

    // Plays the frames that lasted the milliseconds after frames of a steady display of 60 refreshes per second, and returns the milliseconds that the timer gave them.
    static std::vector<double> playAfterSteady(std::span<const double> frames, double refreshRate) {
        FrameTimer timer;
        double now = 1000.0;
        static_cast<void>(timer.next(static_cast<std::uint64_t>(now * 1.0e6), refreshRate));
        for (int frame = 0; frame < 30; ++frame) {
            now += kRefresh;
            static_cast<void>(timer.next(static_cast<std::uint64_t>(now * 1.0e6), refreshRate));
        }

        std::vector<double> given;
        for (const double milliseconds : frames) {
            now += milliseconds;
            given.push_back(timer.next(static_cast<std::uint64_t>(now * 1.0e6), refreshRate) * 1000.0);
        }

        return given;
    }

    static constexpr double kRefresh = 1000.0 / 60.0;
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

// The display shows a frame that woke late and the one after it a refresh apart, so both last one, and a refresh that the app missed always counts, also in a late frame.
TEST_F(FrameTimerTest, GivesLateFramesTheRefreshesThatTheDisplayShowed) {
    struct Case {
        std::string_view name;
        std::vector<double> frames;
        std::vector<double> refreshes;
    };

    const std::vector<Case> cases{
        {.name = "Five milliseconds late", .frames = {kRefresh + 5.0, kRefresh - 5.0, kRefresh}, .refreshes = {1.0, 1.0, 1.0}}, {.name = "Ten milliseconds late", .frames = {kRefresh + 10.0, kRefresh - 10.0, kRefresh}, .refreshes = {1.0, 1.0, 1.0}}, {.name = "Late twice in a row", .frames = {kRefresh + 9.0, kRefresh - 4.0, kRefresh - 5.0, kRefresh}, .refreshes = {1.0, 1.0, 1.0, 1.0}}, {.name = "A missed refresh", .frames = {2.0 * kRefresh, kRefresh, kRefresh}, .refreshes = {2.0, 1.0, 1.0}}, {.name = "A missed refresh in a late frame", .frames = {(2.0 * kRefresh) + 5.0, kRefresh - 5.0, kRefresh}, .refreshes = {2.0, 1.0, 1.0}}, {.name = "Every other refresh missed", .frames = {2.0 * kRefresh, 2.0 * kRefresh, 2.0 * kRefresh, kRefresh}, .refreshes = {2.0, 2.0, 2.0, 1.0}}, {.name = "A long wait", .frames = {120.0 * kRefresh, kRefresh}, .refreshes = {120.0, 1.0}},
    };
    for (const double refreshRate : {60.0, 0.0}) {
        for (const Case& test : cases) {
            const std::vector<double> given = playAfterSteady(test.frames, refreshRate);
            for (std::size_t frame = 0; frame < given.size(); ++frame) {
                EXPECT_NEAR(given[frame], test.refreshes[frame] * kRefresh, 0.01) << test.name << ", frame " << frame << ", " << refreshRate;
            }
        }
    }
}

// Frames that take another length for good, such as those of an app that asks for fewer frames without vsync, last what they took from the third one on, and nothing of their time is lost on the way.
TEST_F(FrameTimerTest, FollowsANewPace) {
    for (const double milliseconds : {1000.0 / 144.0, 1000.0 / 48.0, 1000.0 / 24.0, 1000.0 / 7.0, 1000.0 / 3.0}) {
        const std::vector<double> frames(12, milliseconds);
        const std::vector<double> given = playAfterSteady(frames, 0.0);
        for (std::size_t frame = 2; frame < given.size(); ++frame) {
            EXPECT_NEAR(given[frame], milliseconds, 0.01) << milliseconds << ", frame " << frame;
        }

        EXPECT_NEAR(std::accumulate(given.begin(), given.end(), 0.0), 12.0 * milliseconds, 0.01) << milliseconds;
    }
}

// The frames of an app without vsync have no pace, so the clock of the app takes the time of every one of them.
TEST_F(FrameTimerTest, KeepsTheTimeOfFramesWithoutAPace) {
    std::minstd_rand random(5);
    std::vector<double> frames;
    for (int frame = 0; frame < 2000; ++frame) {
        frames.push_back(6.0 + static_cast<double>(random() % 20000U) / 1000.0);
    }

    const std::vector<double> given = playAfterSteady(frames, 60.0);
    double off = 0.0;
    double farthest = 0.0;
    for (std::size_t frame = 0; frame < given.size(); ++frame) {
        EXPECT_GT(given[frame], 0.0);
        off += given[frame] - frames[frame];
        farthest = std::max(farthest, std::abs(off));
    }

    EXPECT_LT(farthest, kRefresh);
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

// The times of a minute of refreshes that a phone of 60 hertz with Android 10 told, in microseconds, whose noise also plays at other rates. The clock of the app then runs the same steps in every group of frames, and every refresh of the phone holds one.
TEST_F(FrameTimerTest, KeepsTheStepsEvenAtTheTimesThatAPhoneTells) {
    struct Display {
        double refreshRate;
        std::size_t frames;
        std::uint32_t steps;
    };

    std::istringstream file(test::TestFiles::readText(test::TestPaths::getData() / "runtime" / "phone-refreshes.txt"));
    const std::vector<double> times{std::istream_iterator<double>(file), std::istream_iterator<double>()};
    ASSERT_EQ(times.size(), 3600U);

    const double refresh = times.back() / static_cast<double>(times.size() - 1);
    for (const Display& display : {Display{1.0e6 / refresh, 1, 1}, Display{90.0, 3, 2}, Display{120.0, 2, 1}}) {
        FrameTimer timer;
        core::FrameClock clock;
        std::vector<std::uint32_t> steps;
        for (std::size_t frame = 0; frame < times.size(); ++frame) {
            const double noise = times[frame] - static_cast<double>(frame) * refresh;
            const double now = 1.0e6 + static_cast<double>(frame) * 1.0e6 / display.refreshRate + noise;
            clock.advance(timer.next(static_cast<std::uint64_t>(now * 1000.0), 0.0));
            std::uint32_t count = 0;
            while (clock.consumeFixedStep()) {
                ++count;
            }

            steps.push_back(count);
        }

        for (std::size_t first = 0; first + display.frames <= steps.size(); ++first) {
            const auto group = steps.begin() + static_cast<std::ptrdiff_t>(first);
            ASSERT_EQ(std::accumulate(group, group + static_cast<std::ptrdiff_t>(display.frames), 0U), display.steps) << display.refreshRate << " refreshes, frame " << first;
        }
    }
}

} // namespace haylen::platform
