#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <random>
#include <string>
#include <vector>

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

    // Where a finger stands that moves up at 1000 units a second and brakes from 0.15 seconds on.
    static float getBrakingPlace(double seconds) {
        const double braked = std::max(0.0, seconds - 0.15);
        return static_cast<float>(-(1000.0 * seconds - 3000.0 * braked * braked));
    }

    math::Vec2 origin{100.0F, 200.0F};
    std::mt19937 random{17};
    VelocityTracker tracker;
    math::Vec2 newest;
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

// The samples are the touches of a flick of XCUITest on an iPhone, which UIKit handed a scroll view, and UIKit flung the view at 778 points per second.
TEST_F(VelocityTrackerTest, SettlesAtTheSpeedThatAScrollViewOfAppleFlingsWith) {
    double seconds = 5.0;
    for (const float position : {330.0F, 319.67F, 307.33F, 293.67F, 279.33F, 264.67F, 249.33F, 234.0F, 219.0F, 203.67F, 189.0F, 174.67F, 161.33F, 148.67F, 138.0F}) {
        tracker.add(seconds, {0.0F, position});
        seconds += 1.0 / 60.0;
    }

    EXPECT_NEAR(tracker.getSettledVelocity(seconds).y, -778.0F, 778.0F * 0.01F);
    EXPECT_GT(tracker.getVelocity(seconds).y, -700.0F);
    EXPECT_EQ(tracker.getSettledVelocity(seconds + 0.1).y, 0.0F);

    tracker.clear();
    tracker.add(9.0, {0.0F, 20.0F});
    tracker.add(9.01, {0.0F, 10.0F});
    EXPECT_NEAR(tracker.getSettledVelocity(9.01).y, -1000.0F, 1.0F);
}

// A finger that keeps its speed and then brakes until it lifts, whose touches a screen reports 60, 120 or 240 times a second, or unevenly while the app is loaded.
TEST_F(VelocityTrackerTest, SettlesAtTheSameSpeedAtEveryRateOfTheTouches) {
    for (const std::vector<double>& gaps : {std::vector{1.0 / 60.0}, std::vector{1.0 / 120.0}, std::vector{1.0 / 240.0}, std::vector{1.0 / 60.0, 1.0 / 120.0, 1.0 / 40.0}}) {
        tracker.clear();
        std::vector<double> ages{0.0};
        while (ages.back() < 0.2) {
            ages.push_back(ages.back() + gaps[(ages.size() - 1) % gaps.size()]);
        }

        for (std::size_t index = ages.size(); index-- > 0;) {
            const double seconds = 0.25 - ages[index];
            tracker.add(seconds, {0.0F, getBrakingPlace(seconds)});
        }

        EXPECT_NEAR(tracker.getSettledVelocity(0.25).y, -600.0F, 600.0F * 0.02F) << "The touches come " << 1.0 / gaps.front() << " times a second.";
    }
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

// The frames of a display take equal steps of a steady finger, 5 milliseconds behind it, however the samples of the screen fall between them.
TEST_F(VelocityTrackerTest, FindsASteadyFingerAtEvenStepsWhateverTheTimesOfItsSamples) {
    for (const std::vector<double>& gaps : {std::vector<double>{1.0 / 90.0}, {1.0 / 120.0}, {1.0 / 240.0}, {0.008, 0.009, 0.008}}) {
        SCOPED_TRACE("The first gap is " + std::to_string(gaps.front()));
        tracker.clear();
        double sample = 0.0;
        std::size_t count = 0;
        for (int frame = 1; frame <= 40; ++frame) {
            const double refresh = frame / 60.0;
            for (; sample <= refresh; sample += gaps[count++ % gaps.size()]) {
                newest = {0.0F, static_cast<float>(1200.0 * sample)};
                tracker.add(sample, newest);
            }

            EXPECT_NEAR((newest + tracker.findDragOffset(refresh)).y, 1200.0 * (refresh - 0.005), 0.8) << "in frame " << frame;
        }
    }
}

// Samples in step with the display, a finger that rests and samples too close or too far apart leave the drag at the newest place.
TEST_F(VelocityTrackerTest, DragsToTheNewestPlaceWithoutSamplesToReadBetween) {
    tracker.add(1.0, {0.0F, 0.0F});
    tracker.add(1.01, {0.0F, 12.0F});
    EXPECT_NE(tracker.findDragOffset(1.012).y, 0.0F);
    EXPECT_EQ(tracker.findDragOffset(0.0), math::Vec2{});
    EXPECT_EQ(tracker.findDragOffset(1.03), math::Vec2{});
    tracker.add(1.011, {0.0F, 13.0F});
    EXPECT_EQ(tracker.findDragOffset(1.017), math::Vec2{});
    tracker.add(1.05, {0.0F, 30.0F});
    EXPECT_EQ(tracker.findDragOffset(1.056), math::Vec2{});
}

} // namespace haylen::ui
