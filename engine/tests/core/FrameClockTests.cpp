#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <random>
#include <span>
#include <stdexcept>
#include <vector>

#include "haylen/core/FrameClock.hpp"

namespace haylen::core {

class FrameClockTest : public ::testing::Test {
  protected:
    // A display of the refreshes per second, on which so many frames in a row always hold the same number of steps of 1/60 of a second, and how often in a minute its real rate moves the steps by one.
    struct Display {
        double refreshRate;
        std::size_t frames;
        std::uint32_t steps;
        std::size_t moves;
    };

    static constexpr double kStep = 1.0 / 60.0;

    // The seconds of the frames of a minute, whose times are off by the noise at most.
    static std::vector<double> getFrames(double refreshRate, double noise, std::uint32_t seed) {
        std::minstd_rand random(seed);
        std::vector<double> frames;
        double before = 0.0;
        const auto count = static_cast<int>(refreshRate * 60.0);
        for (int frame = 1; frame <= count; ++frame) {
            const double share = (2.0 * static_cast<double>(random()) / static_cast<double>(std::minstd_rand::max())) - 1.0;
            const double time = (frame / refreshRate) + (noise * share);
            frames.push_back(time - before);
            before = time;
        }

        return frames;
    }

    static std::uint32_t consume(FrameClock& clock) {
        std::uint32_t steps = 0;
        while (clock.consumeFixedStep()) {
            ++steps;
        }

        return steps;
    }

    static std::vector<std::uint32_t> play(FrameClock& clock, std::span<const double> frames) {
        std::vector<std::uint32_t> steps;
        for (const double seconds : frames) {
            clock.advance(seconds);
            steps.push_back(consume(clock));
        }

        return steps;
    }

    // Counts the runs of frames of the display that hold another number of steps than its pace.
    static std::size_t countUneven(std::span<const std::uint32_t> steps, const Display& display) {
        std::size_t uneven = 0;
        for (std::size_t first = 0; first + display.frames <= steps.size(); ++first) {
            std::uint32_t sum = 0;
            for (const std::uint32_t count : steps.subspan(first, display.frames)) {
                sum += count;
            }

            uneven += sum == display.steps ? 0 : 1;
        }

        return uneven;
    }
};

TEST_F(FrameClockTest, AccumulatesFixedStepsAndClampsSpikes) {
    FrameClock clock(0.1, 0.25);
    clock.advance(0.35);
    EXPECT_DOUBLE_EQ(clock.getUnscaledDelta(), 0.25);

    int steps = 0;
    while (clock.consumeFixedStep()) {
        ++steps;
    }

    EXPECT_EQ(steps, 2);
    EXPECT_NEAR(clock.getInterpolation(), 0.5, 1e-9);
    EXPECT_EQ(clock.getFrameIndex(), 1U);
    EXPECT_DOUBLE_EQ(clock.getFixedStep(), 0.1);

    clock.advance(-1.0);
    EXPECT_DOUBLE_EQ(clock.getDelta(), 0.0);
}

TEST_F(FrameClockTest, TimeScaleAffectsScaledTimeOnly) {
    FrameClock clock;
    clock.setTimeScale(0.5);
    clock.advance(0.1);
    EXPECT_DOUBLE_EQ(clock.getDelta(), 0.05);
    EXPECT_DOUBLE_EQ(clock.getUnscaledDelta(), 0.1);
    EXPECT_DOUBLE_EQ(clock.getElapsed(), 0.05);
    EXPECT_DOUBLE_EQ(clock.getTimeScale(), 0.5);

    clock.setTimeScale(-2.0);
    EXPECT_DOUBLE_EQ(clock.getTimeScale(), 0.0);
}

// A huge finite scale owes more fixed steps than a frame runs, and the frame drops the rest so it ends.
TEST_F(FrameClockTest, RunsABoundedNumberOfFixedStepsAtHugeTimeScales) {
    FrameClock clock;
    clock.setTimeScale(1.0e18);
    clock.advance(1.0 / 60.0);
    std::uint32_t steps = 0;
    while (clock.consumeFixedStep()) {
        ++steps;
    }

    EXPECT_EQ(steps, FrameClock::kDefaultMaxFixedSteps);
    EXPECT_LT(clock.getInterpolation(), 1.0);
}

// A frame that owes more steps than its limit runs the limit and drops the rest of its time, so the scaled time of the frame shrinks with the steps and the game slows down evenly.
TEST_F(FrameClockTest, CapsTheFixedStepsOfAFrameAndSlowsItsTime) {
    FrameClock clock(0.25, 2.0, 3);
    clock.advance(1.0);
    std::uint32_t steps = 0;
    while (clock.consumeFixedStep()) {
        ++steps;
    }

    EXPECT_EQ(steps, 3U);
    EXPECT_DOUBLE_EQ(clock.getDelta(), 0.75);
    EXPECT_DOUBLE_EQ(clock.getDroppedTime(), 0.25);
    EXPECT_DOUBLE_EQ(clock.getElapsed(), 0.75);
    EXPECT_EQ(clock.getMaxFixedSteps(), 3U);

    // A frame that keeps up drops nothing.
    clock.advance(0.25);
    EXPECT_DOUBLE_EQ(clock.getDroppedTime(), 0.0);
    EXPECT_TRUE(clock.consumeFixedStep());
    EXPECT_FALSE(clock.consumeFixedStep());
}

TEST_F(FrameClockTest, RefusesTimeScalesThatAreNotFinite) {
    FrameClock clock;
    clock.setTimeScale(2.0);
    EXPECT_THROW(clock.setTimeScale(std::numeric_limits<double>::infinity()), std::invalid_argument);
    EXPECT_THROW(clock.setTimeScale(std::numeric_limits<double>::quiet_NaN()), std::invalid_argument);
    EXPECT_DOUBLE_EQ(clock.getTimeScale(), 2.0);
}

TEST_F(FrameClockTest, PauseStopsFixedStepsAndGatesProcessModes) {
    FrameClock clock(0.1, 1.0);
    clock.setPaused(true);
    clock.advance(0.35);
    EXPECT_FALSE(clock.consumeFixedStep());
    EXPECT_DOUBLE_EQ(clock.getDelta(), 0.35);
    EXPECT_FALSE(clock.canProcess(ProcessMode::Inherit));
    EXPECT_FALSE(clock.canProcess(ProcessMode::Pausable));
    EXPECT_TRUE(clock.canProcess(ProcessMode::WhenPaused));
    EXPECT_TRUE(clock.canProcess(ProcessMode::Always));
    EXPECT_FALSE(clock.canProcess(ProcessMode::Disabled));

    // Time that passed while paused never turns into a burst of fixed steps.
    clock.setPaused(false);
    EXPECT_TRUE(clock.canProcess(ProcessMode::Pausable));
    EXPECT_FALSE(clock.canProcess(ProcessMode::WhenPaused));
    clock.advance(0.1);
    int steps = 0;
    while (clock.consumeFixedStep()) {
        ++steps;
    }

    EXPECT_EQ(steps, 1);
}

TEST_F(FrameClockTest, SkipsTheFirstDeltaAfterAResume) {
    FrameClock clock(0.1, 10.0);
    clock.skipNextDelta();
    clock.advance(5.0);
    EXPECT_DOUBLE_EQ(clock.getUnscaledDelta(), 0.0);
    EXPECT_FALSE(clock.consumeFixedStep());
    clock.advance(0.2);
    EXPECT_DOUBLE_EQ(clock.getDelta(), 0.2);
}

// The frames of these displays end right on the edge of a step, where the noise in the times that a display reports decides nothing. The steps move only where the real rate of the display does, by one step in the frames around that moment, and their number stays the time of the frames.
TEST_F(FrameClockTest, KeepsThePaceOfTheStepsOnTheEdgeOfAStep) {
    const std::vector<Display> displays{{59.94, 1, 1, 4}, {59.997, 1, 1, 1}, {60.0, 1, 1, 0}, {60.05, 1, 1, 3}, {30.0, 1, 2, 0}, {50.0, 5, 6, 0}, {75.0, 5, 4, 0}, {90.0, 3, 2, 0}, {120.0, 2, 1, 0}, {119.88, 2, 1, 4}, {144.0, 12, 5, 0}, {240.0, 4, 1, 0}};
    for (const Display& display : displays) {
        for (const double noise : {0.0, 0.000002, 0.0001, 0.0002}) {
            for (const std::uint32_t seed : {1U, 2U, 3U}) {
                SCOPED_TRACE(::testing::Message() << display.refreshRate << " refreshes, " << noise * 1.0e6 << " microseconds, seed " << seed);
                FrameClock clock(kStep);
                const std::vector<double> frames = getFrames(display.refreshRate, noise, seed);
                const std::vector<std::uint32_t> steps = play(clock, frames);

                EXPECT_LE(countUneven(steps, display), display.moves * display.frames);

                double seconds = 0.0;
                for (const double frame : frames) {
                    seconds += frame;
                }

                std::uint32_t sum = 0;
                for (const std::uint32_t count : steps) {
                    sum += count;
                }

                EXPECT_NEAR(sum, seconds / kStep, 1.05);
            }
        }
    }
}

// A server hands every tick the same time, whose steps are those that the time holds in every tick.
TEST_F(FrameClockTest, RunsTheSameStepsInEveryTickOfAServer) {
    for (const int rate : {10, 12, 15, 20, 30, 60}) {
        FrameClock clock(kStep);
        const std::vector<double> ticks(static_cast<std::size_t>(rate) * 60, 1.0 / rate);
        for (const std::uint32_t steps : play(clock, ticks)) {
            ASSERT_EQ(steps, 60U / static_cast<std::uint32_t>(rate)) << rate;
        }
    }
}

// An app that asks for fewer frames than the limits of a frame hold still runs at its usual speed, also with frames that come a little early or late, while a frame that nobody asked for keeps the limits.
TEST_F(FrameClockTest, RunsAnAppOfFewFramesAtItsUsualSpeed) {
    for (const int rate : {1, 3, 4, 5, 7, 8, 10, 30}) {
        FrameClock clock(kStep);
        std::uint32_t steps = 0;
        for (const double seconds : getFrames(rate, 0.002, 3)) {
            clock.advance(seconds, rate);
            EXPECT_DOUBLE_EQ(clock.getDroppedTime(), 0.0) << rate;
            steps += consume(clock);
        }

        EXPECT_NEAR(steps, 3600.0, 1.2) << rate;
        EXPECT_NEAR(clock.getElapsed(), 60.0, 0.003) << rate;
    }

    FrameClock clock(kStep);
    clock.advance(5.0, 60);
    EXPECT_DOUBLE_EQ(clock.getUnscaledDelta(), 0.25);
    EXPECT_EQ(consume(clock), FrameClock::kDefaultMaxFixedSteps);
}

// The place between two steps never leaves them, also in the frames whose step runs a little early or late, and the owed steps count down while they run.
TEST_F(FrameClockTest, KeepsTheInterpolationBetweenTheLastTwoSteps) {
    FrameClock clock(kStep);
    double lowest = 1.0;
    double highest = 0.0;
    for (const double seconds : getFrames(59.94, 0.0002, 7)) {
        clock.advance(seconds);
        std::uint32_t owed = clock.getOwedFixedSteps();
        while (clock.consumeFixedStep()) {
            EXPECT_EQ(clock.getOwedFixedSteps(), --owed);
        }

        lowest = std::min(lowest, clock.getInterpolation());
        highest = std::max(highest, clock.getInterpolation());
    }

    EXPECT_DOUBLE_EQ(lowest, 0.0);
    EXPECT_DOUBLE_EQ(highest, 1.0);
}

} // namespace haylen::core
