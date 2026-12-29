#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <optional>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

#include "haylen/ui/input/VelocityTracker.hpp"
#include "ui/Scroller.hpp"

namespace haylen::ui {

class ScrollerTest : public ::testing::Test {
  protected:
    using Motion = Context::WheelScroll::Motion;

    ScrollerTest() {
        scroller.setPhysics(ScrollPhysics::Bounce, ScrollPhysics::Bounce, false, true);
    }

    static constexpr float kStep = 1.0F / 60.0F;
    static constexpr int kMaxSteps = 2000;

    // Runs the scroller until it rests and returns the steps it took, which throws when it does not rest within the steps of half a minute.
    int settle() {
        int steps = 0;
        while (!scroller.isResting()) {
            if (steps == kMaxSteps) {
                throw std::runtime_error("The scroller did not come to rest.");
            }

            scroller.update(kStep);
            ++steps;
        }

        return steps;
    }

    // Drags the content at a steady speed until its speed is the speed of the drag, and lets it go.
    void flick(double speed) {
        scroller.grab(0.0, 0.0, false);
        for (int step = 0; step < 60; ++step) {
            scroller.drag(speed * static_cast<double>(kStep), speed, false);
        }

        scroller.release(speed, 0.0F);
    }

    Scroller scroller;
};

TEST_F(ScrollerTest, FlingsAndComesToRest) {
    scroller.setRange(100000.0, 600.0);
    scroller.grab(0.0, 0.0, false);
    for (int step = 0; step < 10; ++step) {
        scroller.drag(50.0, 3000.0, false);
    }

    EXPECT_NEAR(scroller.getVelocity(), 3000.0, 1.0);
    scroller.release(3000.0, 0.0F);

    double offset = scroller.getOffset();
    double speed = scroller.getVelocity();
    for (int step = 0; !scroller.isResting(); ++step) {
        ASSERT_LT(step, kMaxSteps) << "The scroller did not come to rest.";
        ASSERT_TRUE(scroller.update(kStep));
        EXPECT_GT(scroller.getOffset(), offset);
        EXPECT_LE(std::fabs(scroller.getVelocity()), speed);
        offset = scroller.getOffset();
        speed = std::fabs(scroller.getVelocity());
    }

    ASSERT_TRUE(scroller.isResting());
    EXPECT_GT(scroller.getOffset(), 1000.0);
    EXPECT_LT(scroller.getOffset(), 100000.0);
}

TEST_F(ScrollerTest, SpringsBackFromBeyondTheEnds) {
    scroller.setRange(1000.0, 600.0);
    scroller.grab(0.0, 0.0, false);
    for (int step = 0; step < 4; ++step) {
        scroller.drag(-50.0, -3000.0, false);
    }

    EXPECT_LT(scroller.getOverscroll(), 0.0);
    EXPECT_GT(scroller.getOverscroll(), -200.0);

    scroller.release(-3000.0, 0.0F);
    EXPECT_GT(settle(), 0);
    EXPECT_DOUBLE_EQ(scroller.getOffset(), 0.0);

    scroller.jumpTo(1000.0);
    scroller.grab(120.0, 7200.0, false);
    scroller.release(7200.0, 0.0F);
    settle();
    EXPECT_DOUBLE_EQ(scroller.getOffset(), 1000.0);
}

TEST_F(ScrollerTest, StretchesLessTheFartherItIsPulledAndReturnsAlongTheSameCurve) {
    // A short pull stretches by about half its length, a long one by less for each unit, and the stretch never reaches the length of the view.
    scroller.setRange(1000.0, 600.0);
    scroller.grab(-20.0, -1200.0, false);
    const double first = -scroller.getOverscroll();
    EXPECT_GT(first, 10.0);
    EXPECT_LT(first, 11.0);

    for (int step = 0; step < 100; ++step) {
        scroller.drag(-20.0, -1200.0, false);
    }

    const double far = -scroller.getOverscroll();
    scroller.drag(-20.0, -1200.0, false);
    EXPECT_LT(-scroller.getOverscroll() - far, first / 4.0);
    EXPECT_LT(-scroller.getOverscroll(), 600.0);

    // Pulling back by the same distance brings the content back to its end.
    scroller.drag(20.0 * 102.0, 0.0, false);
    EXPECT_NEAR(scroller.getOffset(), 0.0, 1e-6);
}

TEST_F(ScrollerTest, GlidesThroughTheStepsOfAWheel) {
    // Each step of a wheel moves the target, so steps that follow one another add up while the content glides there without passing it.
    scroller.setRange(5000.0, 600.0);
    scroller.follow({.distance = 64.0F, .motion = Motion::Glide}, 1.0);
    EXPECT_DOUBLE_EQ(scroller.getOffset(), 0.0);
    scroller.update(kStep);
    scroller.follow({.distance = 64.0F, .motion = Motion::Glide}, 1.0);
    EXPECT_DOUBLE_EQ(scroller.getTarget(), 128.0);
    double offset = scroller.getOffset();
    for (int step = 0; !scroller.isResting(); ++step) {
        ASSERT_LT(step, kMaxSteps) << "The scroller did not come to rest.";
        scroller.update(kStep);
        EXPECT_GE(scroller.getOffset(), offset);
        EXPECT_LE(scroller.getOffset(), 128.0);
        offset = scroller.getOffset();
    }

    ASSERT_TRUE(scroller.isResting());
    EXPECT_DOUBLE_EQ(scroller.getOffset(), 128.0);
}

// Fingers on a trackpad drag the content and stretch it past an end, and once they leave the content flings or springs back at once, as it does after a finger leaves the screen.
TEST_F(ScrollerTest, FollowsFingersOnATrackpadAndSpringsBackTheMomentTheyLeave) {
    scroller.setRange(1000.0, 600.0);
    scroller.follow({.distance = 30.0F, .motion = Motion::Drag}, 1.0);
    EXPECT_DOUBLE_EQ(scroller.getOffset(), 30.0);
    scroller.follow({.distance = 1100.0F, .motion = Motion::Drag}, 1.0);
    EXPECT_GT(scroller.getOverscroll(), 0.0);

    // Fingers that rest keep the content stretched, and no motion runs until they leave.
    for (int step = 0; step < 30; ++step) {
        scroller.follow({.motion = Motion::Drag}, 1.0);
        scroller.update(kStep);
    }

    EXPECT_GT(scroller.getOverscroll(), 0.0);
    scroller.follow({.motion = Motion::Drag, .lifted = true}, 1.0);
    scroller.update(kStep);
    EXPECT_LT(scroller.getOverscroll(), 130.0);
    EXPECT_LT(settle(), 40);
    EXPECT_DOUBLE_EQ(scroller.getOffset(), 1000.0);
}

TEST_F(ScrollerTest, FlingsWhenFingersLeaveATrackpadAndStopsWhenTheyTouchItAgain) {
    scroller.setRange(100000.0, 600.0);
    for (int step = 0; step < 6; ++step) {
        scroller.follow({.distance = 40.0F, .velocity = 2400.0F, .motion = Motion::Drag}, 1.0);
    }

    scroller.follow({.velocity = 2400.0F, .motion = Motion::Drag, .lifted = true}, 1.0);

    for (int step = 0; step < 10; ++step) {
        scroller.update(kStep);
    }

    const double flung = scroller.getOffset();
    EXPECT_GT(flung, 400.0);
    EXPECT_FALSE(scroller.isResting());
    scroller.follow({.touched = true}, 1.0);
    EXPECT_TRUE(scroller.isResting());
    scroller.update(kStep);
    EXPECT_DOUBLE_EQ(scroller.getOffset(), flung);
}

// A precise device that reports no phases moves the content within its range and never stretches it, since nothing tells when its fingers leave.
TEST_F(ScrollerTest, MovesThePointsOfADeviceWithoutPhasesWithinTheRange) {
    scroller.setRange(1000.0, 600.0);
    scroller.follow({.distance = 30.0F, .motion = Motion::Free}, 1.0);
    EXPECT_DOUBLE_EQ(scroller.getOffset(), 30.0);
    scroller.follow({.distance = 2000.0F, .motion = Motion::Free}, 1.0);
    EXPECT_DOUBLE_EQ(scroller.getOffset(), 1000.0);
    EXPECT_TRUE(scroller.isResting());
}

TEST_F(ScrollerTest, StopsAtTheEndsWhenItJumps) {
    scroller.setRange(500.0, 600.0);
    scroller.jumpTo(-40.0);
    EXPECT_DOUBLE_EQ(scroller.getOffset(), 0.0);
    scroller.jumpTo(900.0);
    EXPECT_DOUBLE_EQ(scroller.getOffset(), 500.0);
    EXPECT_TRUE(scroller.isResting());
}

TEST_F(ScrollerTest, FollowsATargetThatMovesWithoutOvershooting) {
    scroller.setRange(5000.0, 600.0);
    scroller.animateTo(500.0);

    for (int step = 0; step < 5; ++step) {
        scroller.update(kStep);
    }

    EXPECT_GT(scroller.getOffset(), 0.0);
    EXPECT_LT(scroller.getOffset(), 500.0);

    scroller.animateTo(800.0);
    double offset = scroller.getOffset();
    for (int step = 0; !scroller.isResting(); ++step) {
        ASSERT_LT(step, kMaxSteps) << "The scroller did not come to rest.";
        scroller.update(kStep);
        EXPECT_GE(scroller.getOffset(), offset);
        EXPECT_LE(scroller.getOffset(), 800.0);
        offset = scroller.getOffset();
    }

    ASSERT_TRUE(scroller.isResting());
    EXPECT_DOUBLE_EQ(scroller.getOffset(), 800.0);
}

TEST_F(ScrollerTest, ShiftsTheOffsetAndTheTargetTogether) {
    scroller.setRange(5000.0, 600.0);
    scroller.animateTo(1000.0);
    scroller.update(kStep);
    const double before = scroller.getOffset();
    scroller.shift(200.0);
    EXPECT_DOUBLE_EQ(scroller.getOffset(), before + 200.0);
    EXPECT_DOUBLE_EQ(scroller.getTarget(), 1200.0);
    EXPECT_TRUE(scroller.isAnimating());
    settle();
    EXPECT_DOUBLE_EQ(scroller.getOffset(), 1200.0);
}

TEST_F(ScrollerTest, KeepsTheShareOfItsSpeedEachMillisecondThatItsBounceDeceleratesWith) {
    scroller.setRange(1000000.0, 600.0);
    flick(3000.0);
    const double speed = scroller.getVelocity();
    scroller.update(kStep);
    const double milliseconds = static_cast<double>(kStep) * 1000.0;
    EXPECT_NEAR(scroller.getVelocity() / speed, std::pow(0.998, milliseconds), 1e-6);

    scroller.stop();
    scroller.setPhysics(ScrollPhysics::Bounce, ScrollPhysics::Bounce, true, true);
    flick(3000.0);
    const double fast = scroller.getVelocity();
    scroller.update(kStep);
    EXPECT_NEAR(scroller.getVelocity() / fast, std::pow(0.99, milliseconds), 1e-6);
}

TEST_F(ScrollerTest, StretchFlingsAsFarAndAsLongAsTheSplineOfItsSpeedGives) {
    constexpr double kFriction = 0.015 * 9.80665 * 39.37 * 160.0 * 0.84;
    constexpr double kRate = 2.3582017;
    scroller.setPhysics(ScrollPhysics::Stretch, ScrollPhysics::Stretch, false, true);
    scroller.setRange(1000000.0, 600.0);
    scroller.jumpTo(1000.0);
    flick(3000.0);

    const double speed = scroller.getVelocity();
    const double reach = std::log(0.35 * speed / kFriction);
    const double distance = kFriction * std::exp(kRate / (kRate - 1.0) * reach);
    const double duration = std::exp(reach / (kRate - 1.0));
    const double start = scroller.getOffset();
    const int steps = settle();
    EXPECT_NEAR(scroller.getOffset() - start, distance, distance * 0.01);
    EXPECT_NEAR(steps * static_cast<double>(kStep), duration, 0.1);
}

// The touches of two flicks on a phone with Android 10 whose maker set the friction 0.012, and how far and how fast the list of the system went with them, in pixels at 2.625 pixels a point. Its lists go 18 percent farther than the friction of Android itself gives.
TEST_F(ScrollerTest, StretchFlingsAsTheListOfAPhoneWithAFrictionOfItsOwn) {
    struct Flick {
        std::vector<double> milliseconds;
        double step;
        double way;
        double secondsToTenths;
    };
    const std::vector<Flick> flicks{
        {.milliseconds = {0, 8, 16, 25, 33, 41, 50, 58, 66, 75, 83, 91, 100, 108, 116, 125, 133, 141, 150}, .step = 23.1111, .way = 653.0, .secondsToTenths = 0.246},
        {.milliseconds = {0, 8, 16, 25, 33, 41, 50, 58, 66, 75, 83, 91, 100}, .step = 34.6667, .way = 1320.0, .secondsToTenths = 0.333},
    };
    for (const Flick& flick : flicks) {
        SCOPED_TRACE(flick.way);
        VelocityTracker tracker;
        for (std::size_t index = 0; index < flick.milliseconds.size(); ++index) {
            tracker.add(flick.milliseconds[index] / 1000.0, {0.0F, static_cast<float>(flick.step * static_cast<double>(index))});
        }

        Scroller list;
        list.setPhysics(ScrollPhysics::Stretch, ScrollPhysics::Stretch, false, true);
        list.setScreen(1.0 / 2.625, {.friction = 0.012F, .minimumSpeed = 50.0F, .maximumSpeed = 8000.0F});
        list.setRange(100000.0, 411.0);
        list.grab(0.0, 0.0, false);
        list.release(tracker.getVelocity(flick.milliseconds.back() / 1000.0).y, 0.0F);
        const double way = list.getLanding();
        EXPECT_NEAR(way, flick.way, flick.way * 0.02);

        double sinceHalf = 0.0;
        for (int step = 0; step < 2000 && list.getOffset() < way * 0.9; ++step) {
            sinceHalf += list.getOffset() >= way * 0.5 ? 0.001 : 0.0;
            list.update(0.001F);
        }

        EXPECT_NEAR(sinceHalf, flick.secondsToTenths, flick.secondsToTenths * 0.02);
    }
}

// Content stretches by the small share of the view that the lists of Android give for a pull, never by more than a pull of the whole view gives, also after a hard fling into the end, and goes back to rest there.
TEST_F(ScrollerTest, StretchesByTheSmallShareOfTheViewThatAndroidGives) {
    scroller.setPhysics(ScrollPhysics::Stretch, ScrollPhysics::Stretch, false, true);
    scroller.setRange(1000.0, 1000.0);
    for (const auto& [pull, share] : {std::pair{50.0, 0.0062}, std::pair{250.0, 0.0180}, std::pair{500.0, 0.0237}, std::pair{1000.0, 0.0320}, std::pair{3000.0, 0.0320}}) {
        scroller.jumpTo(1000.0);
        scroller.grab(pull, 0.0, false);
        EXPECT_NEAR(scroller.getOverscroll() / 1000.0, share, 0.0002) << pull;
        scroller.drag(-std::min(pull, 1000.0), 0.0, false);
        EXPECT_NEAR(scroller.getOverscroll(), 0.0, 0.01) << pull;
    }

    scroller.jumpTo(900.0);
    flick(8000.0);
    double most = 0.0;
    for (int step = 0; !scroller.isResting(); ++step) {
        ASSERT_LT(step, 120) << "The stretch did not come to rest.";
        scroller.update(kStep);
        most = std::max(most, scroller.getOverscroll());
    }

    EXPECT_GT(most, 20.0);
    EXPECT_LE(most, 32.1);
    EXPECT_DOUBLE_EQ(scroller.getOffset(), 1000.0);
}

// A finger that moves at one speed over the glass flings the content by the same points for the same time, whatever size the design gives the units of the UI, and the largest speed of a fling is one of the glass too.
TEST_F(ScrollerTest, FlingsByThePointsOfTheScreenInUnitsOfAnySize) {
    for (const ScrollPhysics physics : {ScrollPhysics::Stretch, ScrollPhysics::Bounce, ScrollPhysics::Clamp}) {
        for (const double speed : {800.0, 3000.0, 9000.0, 40000.0}) {
            SCOPED_TRACE(static_cast<int>(physics) * 100000 + static_cast<int>(speed));
            std::optional<std::pair<double, int>> first;
            for (const double points : {1.0, 0.381, 2.5}) {
                scroller = Scroller();
                scroller.setPhysics(physics, physics, false, true);
                scroller.setScreen(points, {});
                scroller.setRange(1e7, 600.0);
                scroller.jumpTo(1000.0);
                scroller.grab(0.0, 0.0, false);
                scroller.release(speed / points, 0.0F);
                const int steps = settle();
                const double way = (scroller.getOffset() - 1000.0) * points;
                if (!first) {
                    first = {way, steps};
                    continue;
                }

                EXPECT_NEAR(way, first->first, first->first * 0.001) << points;
                EXPECT_NEAR(steps, first->second, 1) << points;
            }
        }
    }
}

// A release lands on the place that an area gives it: near its own end along its curve, and elsewhere with the spring. The content starts at the speed of the finger, never turns back and never passes the place.
TEST_F(ScrollerTest, LandsOnAPlaceFromTheSpeedOfTheFingerWithoutPassingIt) {
    for (const ScrollPhysics physics : {ScrollPhysics::Bounce, ScrollPhysics::Stretch, ScrollPhysics::Clamp}) {
        for (const double speed : {-3000.0, -600.0, 600.0, 3000.0, 9000.0}) {
            scroller = {};
            scroller.setPhysics(physics, physics, true, true);
            scroller.setRange(200000.0, 600.0);
            scroller.jumpTo(100000.0);
            flick(speed);
            const double start = scroller.getOffset();
            EXPECT_EQ(scroller.getFlick(), speed < 0.0 ? -1 : 1);
            ASSERT_TRUE(scroller.takeRelease());
            EXPECT_FALSE(scroller.takeRelease());

            const Scroller released = scroller;
            const double way = scroller.getLanding() - start;
            for (const double share : {0.7, 1.0, 1.6, 4.0}) {
                SCOPED_TRACE(std::to_string(static_cast<int>(physics)) + " " + std::to_string(speed) + " " + std::to_string(share));
                scroller = released;
                const double place = start + way * share;
                scroller.land(place);
                scroller.update(kStep);
                if (share < 2.0) {
                    EXPECT_NEAR(scroller.getOffset() - start, speed * static_cast<double>(kStep), std::fabs(speed) * static_cast<double>(kStep) * 0.35);
                }

                for (int step = 0; step < kMaxSteps && !scroller.isResting(); ++step) {
                    const double before = scroller.getOffset();
                    ASSERT_LE((scroller.getOffset() - place) * way, 1e-3);
                    scroller.update(kStep);
                    ASSERT_GE((scroller.getOffset() - before) * way, 0.0);
                }

                EXPECT_TRUE(scroller.isResting());
                EXPECT_NEAR(scroller.getOffset(), place, 1e-9);
            }
        }
    }
}

TEST_F(ScrollerTest, StaysWithinItsEndsWhenItClampsOrItsAreaShowsNothingPastThem) {
    for (const bool shows : {true, false}) {
        const ScrollPhysics physics = shows ? ScrollPhysics::Clamp : ScrollPhysics::Bounce;
        SCOPED_TRACE(shows);
        scroller = Scroller();
        scroller.setPhysics(physics, physics, false, shows);
        scroller.setRange(1000.0, 600.0);
        scroller.grab(-50.0, -3000.0, false);
        EXPECT_DOUBLE_EQ(scroller.getOverscroll(), 0.0);

        scroller.jumpTo(900.0);
        flick(3000.0);
        settle();
        EXPECT_DOUBLE_EQ(scroller.getOffset(), 1000.0);
    }
}

TEST_F(ScrollerTest, KeepsThePhysicsOfTheGestureThatMovesIt) {
    scroller.setPhysics(ScrollPhysics::Stretch, ScrollPhysics::Clamp, false, true);
    scroller.setRange(1000.0, 600.0);
    scroller.grab(10.0, 600.0, false);
    EXPECT_EQ(scroller.getPhysics(), ScrollPhysics::Stretch);

    scroller.release(600.0, 0.0F);
    settle();
    scroller.follow({.distance = -40.0F, .motion = Motion::Glide}, -1.0);
    EXPECT_EQ(scroller.getPhysics(), ScrollPhysics::Clamp);
}

// A fling that starts late is where a fling released at once is after that time, so an area that takes a fling from another one moves on from where the fling would be.
TEST_F(ScrollerTest, FlingsAsFromTheMomentItWasReleasedAt) {
    Scroller late = scroller;
    scroller.setRange(100000.0, 600.0);
    late.setRange(100000.0, 600.0);
    scroller.release(3000.0, 0.0F);
    scroller.update(kStep);
    late.release(3000.0, kStep);
    late.update(0.0F);

    EXPECT_NEAR(late.getOffset(), scroller.getOffset(), 1e-9);
    EXPECT_NEAR(late.getVelocity(), scroller.getVelocity(), 1e-9);
}

// A chained fling stops at its end and hands on the speed it has there, which is the speed of the release less the friction of the distance it covered, as a decay of the speed gives, with the time of the step left after it.
TEST_F(ScrollerTest, HandsOnTheSpeedThatItsChainedFlingHasAtItsEnd) {
    constexpr double kBounceFriction = 2.002002;
    scroller.setRange(1000.0, 600.0);
    scroller.jumpTo(900.0);
    scroller.grab(0.0, 3000.0, true);
    scroller.release(3000.0, 0.0F);

    std::optional<Scroller::Handoff> handoff;
    for (int step = 0; step < 10 && !handoff; ++step) {
        handoff = scroller.findHandoff(kStep);
        scroller.update(kStep);
    }

    ASSERT_TRUE(handoff.has_value());
    EXPECT_NEAR(handoff->velocity, 3000.0 - kBounceFriction * 100.0, 0.01);
    EXPECT_GE(handoff->late, 0.0F);
    EXPECT_LT(handoff->late, kStep);
    EXPECT_TRUE(scroller.isResting());
    EXPECT_DOUBLE_EQ(scroller.getOffset(), 1000.0);
    EXPECT_FALSE(scroller.findHandoff(kStep).has_value());
}

} // namespace haylen::ui
