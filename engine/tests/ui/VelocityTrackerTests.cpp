#include <gtest/gtest.h>

#include <cmath>
#include <random>

#include "haylen/ui/input/VelocityTracker.hpp"

namespace haylen::ui {

class VelocityTrackerTest : public ::testing::Test {
  protected:
    // Adds samples of a motion at intervals from 2 to 17 milliseconds, as the touches of a platform arrive between frames, and returns the time of the last one.
    double move(double start, double duration, math::Vec2 speed, math::Vec2 acceleration = {}) {
        std::uniform_real_distribution<double> interval(0.002, 0.017);
        double seconds = start;
        while (seconds < start + duration) {
            const auto t = static_cast<float>(seconds - start);
            tracker.add(seconds, origin + speed * t + acceleration * (t * t * 0.5F));
            seconds += interval(random);
        }

        return seconds - 0.0001;
    }

    math::Vec2 origin{100.0F, 200.0F};
    std::mt19937 random{17};
    VelocityTracker tracker;
};

TEST_F(VelocityTrackerTest, MeasuresAConstantSpeedFromSamplesAtIrregularTimes) {
    move(1.0, 0.25, {1234.0F, -640.0F});
    const math::Vec2 velocity = tracker.getVelocity();
    EXPECT_NEAR(velocity.x, 1234.0F, 1234.0F * 0.02F);
    EXPECT_NEAR(velocity.y, -640.0F, 640.0F * 0.02F);
}

// A finger that speeds up flings at the speed it had as it lifted, not at the mean speed of the samples.
TEST_F(VelocityTrackerTest, FollowsAFingerThatSpeedsUp) {
    std::uniform_real_distribution<double> interval(0.004, 0.012);
    double seconds = 0.0;
    double last = 0.0;
    while (seconds < 0.3) {
        tracker.add(seconds, {static_cast<float>(4000.0 * seconds * seconds), 0.0F});
        last = seconds;
        seconds += interval(random);
    }

    EXPECT_NEAR(tracker.getVelocity().x, 8000.0 * last, 8000.0 * last * 0.02);
}

// The curve through a hard brake turns back at its end, which the finger never did, while a finger that really turns back flings the other way.
TEST_F(VelocityTrackerTest, NeverRunsAgainstAFingerThatBrakes) {
    double seconds = 1.0;
    for (const float position : {0.0F, -30.0F, -32.0F, -32.0F}) {
        tracker.add(seconds, {position, 0.0F});
        seconds += 0.016;
    }

    EXPECT_EQ(tracker.getVelocity().x, 0.0F);

    tracker.clear();
    for (const float position : {0.0F, -30.0F, -20.0F, 10.0F}) {
        tracker.add(seconds, {position, 0.0F});
        seconds += 0.016;
    }

    EXPECT_GT(tracker.getVelocity().x, 1000.0F);
}

TEST_F(VelocityTrackerTest, ForgetsTheMotionBeforeAPause) {
    move(0.0, 0.2, {-3000.0F, 0.0F});
    origin = {0.0F, 0.0F};
    tracker.add(0.3, {0.0F, 0.0F});
    tracker.add(0.31, {5.0F, 0.0F});
    EXPECT_NEAR(tracker.getVelocity().x, 500.0F, 1.0F);
}

TEST_F(VelocityTrackerTest, StopsAFingerThatRestsBeforeItLifts) {
    const double last = move(0.0, 0.2, {800.0F, 0.0F});
    EXPECT_GT(tracker.getVelocity(last + 0.01).x, 700.0F);
    EXPECT_EQ(tracker.getVelocity(last + 0.1).x, 0.0F);

    tracker.clear();
    tracker.add(1.0, {});
    EXPECT_EQ(tracker.getVelocity().x, 0.0F);
}

} // namespace haylen::ui
