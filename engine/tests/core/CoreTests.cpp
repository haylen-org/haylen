#include <gtest/gtest.h>

#include <cmath>
#include <cstdint>
#include <limits>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/core/Connection.hpp"
#include "haylen/core/ConnectionScope.hpp"
#include "haylen/core/EventBus.hpp"
#include "haylen/core/FrameClock.hpp"
#include "haylen/core/FrameQueue.hpp"
#include "haylen/core/Json.hpp"
#include "haylen/core/JsonBytes.hpp"
#include "haylen/core/JsonNumber.hpp"
#include "haylen/core/JsonReader.hpp"
#include "haylen/core/LifetimeSource.hpp"
#include "haylen/core/Snapshots.hpp"
#include "haylen/core/StatePart.hpp"
#include "haylen/core/TimerScheduler.hpp"
#include "haylen/core/TypeRegistry.hpp"
#include "haylen/core/Utf8.hpp"

namespace haylen::core {

TEST(FrameClockTest, AccumulatesFixedStepsAndClampsSpikes) {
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

TEST(FrameClockTest, TimeScaleAffectsScaledTimeOnly) {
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
TEST(FrameClockTest, RunsABoundedNumberOfFixedStepsAtHugeTimeScales) {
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
TEST(FrameClockTest, CapsTheFixedStepsOfAFrameAndSlowsItsTime) {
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

TEST(FrameClockTest, RefusesTimeScalesThatAreNotFinite) {
    FrameClock clock;
    clock.setTimeScale(2.0);
    EXPECT_THROW(clock.setTimeScale(std::numeric_limits<double>::infinity()), std::invalid_argument);
    EXPECT_THROW(clock.setTimeScale(std::numeric_limits<double>::quiet_NaN()), std::invalid_argument);
    EXPECT_DOUBLE_EQ(clock.getTimeScale(), 2.0);
}

TEST(FrameClockTest, PauseStopsFixedStepsAndGatesProcessModes) {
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

TEST(FrameClockTest, SkipsTheFirstDeltaAfterAResume) {
    FrameClock clock(0.1, 10.0);
    clock.skipNextDelta();
    clock.advance(5.0);
    EXPECT_DOUBLE_EQ(clock.getUnscaledDelta(), 0.0);
    EXPECT_FALSE(clock.consumeFixedStep());
    clock.advance(0.2);
    EXPECT_DOUBLE_EQ(clock.getDelta(), 0.2);
}

// Runs timers on a clock that accepts long frames, so a test can jump through time in one step.
class TimerSchedulerTest : public ::testing::Test {
  protected:
    void step(double seconds) {
        clock.advance(seconds);
        timers.count(clock);
        timers.fire(clock);
    }

    TimerScheduler timers;
    FrameClock clock{0.1, 10.0, FrameClock::kMaxFixedSteps};
};

TEST_F(TimerSchedulerTest, FiresDelayedAndRepeatingTimers) {
    int once = 0;
    int repeated = 0;
    timers.after(0.5, [&] { ++once; });
    const Connection repeating = timers.every(0.25, [&] { ++repeated; }, 3);

    step(0.3);
    EXPECT_EQ(once, 0);
    EXPECT_EQ(repeated, 1);

    step(0.3);
    EXPECT_EQ(once, 1);
    EXPECT_EQ(repeated, 2);

    step(1.0);
    EXPECT_EQ(repeated, 3);
    EXPECT_FALSE(repeating.isConnected());
    EXPECT_EQ(timers.size(), 0U);
    EXPECT_THROW(static_cast<void>(timers.every(0.25, [] {}, 0)), std::invalid_argument);
    EXPECT_THROW(static_cast<void>(timers.after(0.25, {})), std::invalid_argument);
}

// A week is long enough that a second of 32 bits loses every frame of it. The first minute counts frame by frame, the rest in one step, and the timer fires in the frame that ends the week and again a week later.
TEST(TimerSchedulerWaitTest, FiresAfterAWeekToTheFrame) {
    constexpr double kWeek = 604'800.0;
    for (const double frame : {1.0 / 60.0, 1.0 / 144.0}) {
        TimerScheduler timers;
        FrameClock clock(1.0 / 60.0, kWeek, FrameClock::kMaxFixedSteps);
        int fired = 0;
        timers.every(kWeek, [&fired] { ++fired; }, -1, {.unscaled = true});
        // clang-format off
        const auto step = [&](double seconds) {
            clock.advance(seconds);
            timers.count(clock);
            timers.fire(clock);
        };
        // clang-format on

        const int frames = static_cast<int>(std::round(60.0 / frame));
        for (int index = 0; index < frames; ++index) {
            step(frame);
        }

        step(kWeek - 60.0 - frame / 2.0);
        EXPECT_EQ(fired, 0);
        step(frame);
        EXPECT_EQ(fired, 1);

        // The next week starts at the time that was due, half a frame before the timer fired.
        step(kWeek - frame);
        EXPECT_EQ(fired, 1);
        step(frame);
        EXPECT_EQ(fired, 2);
    }
}

// The time of every frame counts, also of a frame that fires nothing, and the count says when a timer is due, so an app that redraws on change updates the frame that fires it.
TEST_F(TimerSchedulerTest, CountsTheTimeOfEveryFrameAndSaysWhenATimerIsDue) {
    int fired = 0;
    timers.after(0.5, [&fired] { ++fired; });

    clock.advance(0.3);
    EXPECT_FALSE(timers.count(clock));
    clock.advance(0.3);
    EXPECT_TRUE(timers.count(clock));
    EXPECT_EQ(fired, 0);
    timers.fire(clock);
    EXPECT_EQ(fired, 1);

    // A closed scheduler ends its timers and starts no more, as the app stops.
    const Connection waiting = timers.every(1.0, [] {});
    timers.close();
    EXPECT_FALSE(waiting.isConnected());
    EXPECT_THROW(static_cast<void>(timers.after(0.1, [] {})), std::logic_error);
}

TEST_F(TimerSchedulerTest, RefusesSecondsThatAreNotFinite) {
    for (const double seconds : {std::numeric_limits<double>::quiet_NaN(), std::numeric_limits<double>::infinity()}) {
        EXPECT_THROW(static_cast<void>(timers.after(seconds, [] {})), std::invalid_argument);
        EXPECT_THROW(static_cast<void>(timers.every(seconds, [] {}, 1)), std::invalid_argument);
    }

    // A delay below 0 still fires on the next update.
    int fired = 0;
    timers.after(-1.0, [&fired] { ++fired; });
    step(0.0);
    EXPECT_EQ(fired, 1);
}

TEST_F(TimerSchedulerTest, CountsTheTimersThatHaveNotEnded) {
    LifetimeSource owner;
    timers.after(1.0, [] {});
    Connection cancelled = timers.after(1.0, [] {});
    timers.after(1.0, [] {}, {.owner = owner.getLifetime()});
    EXPECT_EQ(timers.size(), 3U);
    cancelled.disconnect();
    owner.end();
    EXPECT_EQ(timers.size(), 1U);
}

TEST_F(TimerSchedulerTest, PauseCancelAndClear) {
    int calls = 0;
    Connection timer = timers.every(0.1, [&] { ++calls; });
    timer.setBlocked(true);
    EXPECT_TRUE(timer.isBlocked());
    step(1.0);
    EXPECT_EQ(calls, 0);

    timer.setBlocked(false);
    step(0.1);
    EXPECT_EQ(calls, 1);

    timer.disconnect();
    step(1.0);
    EXPECT_EQ(calls, 1);
    EXPECT_FALSE(timer.isConnected());

    const Connection cleared = timers.after(0.1, [&] { ++calls; });
    timers.clear();
    step(1.0);
    EXPECT_EQ(calls, 1);
    EXPECT_FALSE(cleared.isConnected());
}

TEST_F(TimerSchedulerTest, TimersEndWithTheLifetimeOfTheirOwner) {
    std::vector<std::string> fired;
    LifetimeSource owner;
    const Connection kept = timers.every(0.1, [&] { fired.emplace_back("kept"); });
    const Connection owned = timers.every(0.1, [&] { fired.emplace_back("owned"); }, -1, {.owner = owner.getLifetime()});

    // A timer that ends its owner in the same update stops the timer of that owner before it fires.
    // clang-format off
    const Connection ending = timers.after(0.05, [&] {
        fired.emplace_back("ending");
        owner.end();
    });
    // clang-format on

    step(0.1);
    EXPECT_EQ(fired, (std::vector<std::string>{"ending", "kept"}));
    EXPECT_FALSE(owned.isConnected());
    EXPECT_FALSE(ending.isConnected());
    EXPECT_TRUE(kept.isConnected());
    EXPECT_EQ(timers.size(), 1U);
}

TEST_F(TimerSchedulerTest, CallbacksCanScheduleAndCancelTimers) {
    std::vector<std::string> events;
    Connection pending;

    // clang-format off
    timers.after(0.1, [&] {
        events.emplace_back("first");
        pending = timers.after(0.1, [&] { events.emplace_back("second"); });
        EXPECT_TRUE(pending.isConnected());
    });
    // clang-format on

    Connection cancelled = timers.after(0.1, [&] { events.emplace_back("cancelled"); });
    timers.after(0.05, [&cancelled] { cancelled.disconnect(); });

    step(0.2);
    EXPECT_EQ(events, (std::vector<std::string>{"first"}));

    step(0.2);
    EXPECT_EQ(events, (std::vector<std::string>{"first", "second"}));
}

TEST_F(TimerSchedulerTest, ClearingFromACallbackDropsEveryTimerWithTheOnesItCreated) {
    int calls = 0;
    Connection created;
    // clang-format off
    timers.after(0.1, [&] {
        created = timers.after(0.1, [&calls] { ++calls; });
        timers.clear();
    });
    // clang-format on

    timers.every(0.15, [&calls] { calls += 10; });

    step(0.2);
    EXPECT_EQ(calls, 0);
    EXPECT_FALSE(created.isConnected());
    EXPECT_EQ(timers.size(), 0U);
    step(1.0);
    EXPECT_EQ(calls, 0);
}

TEST_F(TimerSchedulerTest, ZeroIntervalRepeatsOncePerUpdate) {
    int calls = 0;
    timers.every(0.0, [&] { ++calls; });
    step(1.0);
    step(1.0);
    EXPECT_EQ(calls, 2);
}

// An interval too small to pay back a frame would repeat without end, so the timer drops what it owes past the calls of one update.
TEST_F(TimerSchedulerTest, TinyIntervalsRunABoundedNumberOfTimesPerUpdate) {
    std::uint32_t calls = 0;
    timers.every(1.0e-10F, [&] { ++calls; });
    step(1.0 / 60.0);
    EXPECT_EQ(calls, TimerScheduler::kMaxCallsPerUpdate);
    step(1.0 / 60.0);
    EXPECT_EQ(calls, TimerScheduler::kMaxCallsPerUpdate * 2);
}

TEST_F(TimerSchedulerTest, ProcessModesAndUnscaledTime) {
    std::vector<std::string> fired;
    timers.after(0.5, [&] { fired.emplace_back("pausable"); });
    timers.after(0.5, [&] { fired.emplace_back("menu"); }, {.processMode = ProcessMode::WhenPaused});
    timers.after(0.5, [&] { fired.emplace_back("always"); }, {.processMode = ProcessMode::Always, .unscaled = true});
    timers.after(0.5, [&] { fired.emplace_back("disabled"); }, {.processMode = ProcessMode::Disabled});

    // While paused with the time scale at zero, only the unscaled timer that always runs and the one that runs when paused move, and only the unscaled one makes progress.
    clock.setPaused(true);
    clock.setTimeScale(0.0);
    step(0.6);
    EXPECT_EQ(fired, (std::vector<std::string>{"always"}));

    clock.setTimeScale(1.0);
    step(0.6);
    EXPECT_EQ(fired, (std::vector<std::string>{"always", "menu"}));

    clock.setPaused(false);
    step(0.6);
    EXPECT_EQ(fired, (std::vector<std::string>{"always", "menu", "pausable"}));
    EXPECT_EQ(timers.size(), 1U);
}

TEST_F(TimerSchedulerTest, InheritingTimersFollowTheModeOfTheirParent) {
    ProcessMode parent = ProcessMode::Pausable;
    int calls = 0;
    timers.every(0.1, [&] { ++calls; }, -1, {.parentMode = [&parent] { return parent; }});
    timers.every(0.1, [&] { calls += 100; }, -1, {.processMode = ProcessMode::Pausable, .parentMode = [] { return ProcessMode::Always; }});

    clock.setPaused(true);
    step(0.1);
    EXPECT_EQ(calls, 0);

    parent = ProcessMode::WhenPaused;
    step(0.1);
    EXPECT_EQ(calls, 1) << "An own mode wins over the parent.";
}

TEST_F(TimerSchedulerTest, AConnectionScopeCancelsItsTimers) {
    int calls = 0;
    const Connection connection = timers.every(0.1, [&] { ++calls; });
    {
        ConnectionScope scope;
        scope.add(connection);
        step(0.1);
    }

    step(0.5);
    EXPECT_EQ(calls, 1);
    EXPECT_FALSE(connection.isConnected());
}

// A scheduler of a simulation runs by its steps, and a restore of the snapshots brings back the timers of a step, the ones that fired their last time since then included, and ends the ones that started later.
TEST_F(TimerSchedulerTest, RestoresTheTimersOfAStepOfASimulation) {
    TypeRegistry types;
    FrameQueue queue;
    EventBus events(types, queue);
    Snapshots snapshots(events);
    StatePart<TimerScheduler> part(timers);
    snapshots.add("timers", part.getClient());

    std::vector<int> fired;
    timers.after(0.25, [&] { fired.push_back(1); });
    const Connection repeating = timers.every(0.1, [&] { fired.push_back(2); }, 2);
    const std::uint64_t start = snapshots.save(0);
    timers.advance(0.1);
    timers.advance(0.1);
    const Connection later = timers.after(1.0, [&] { fired.push_back(3); });
    timers.advance(0.1);
    EXPECT_EQ(fired, (std::vector<int>{2, 2, 1}));
    EXPECT_FALSE(repeating.isConnected());

    snapshots.restore(0);
    EXPECT_TRUE(repeating.isConnected());
    EXPECT_FALSE(later.isConnected());
    EXPECT_EQ(snapshots.save(0), start);

    fired.clear();
    for (int index = 0; index < 3; ++index) {
        timers.advance(0.1);
    }

    EXPECT_EQ(fired, (std::vector<int>{2, 2, 1}));
    EXPECT_NE(snapshots.save(1), start);
    EXPECT_THROW(timers.advance(-1.0), std::invalid_argument);
}

// A step inside a step would end the timers that the outer one still walks.
TEST_F(TimerSchedulerTest, RefusesAStepFromTheCallbackOfATimer) {
    int calls = 0;
    // clang-format off
    timers.after(0.1, [&] {
        ++calls;
        EXPECT_THROW(timers.advance(1.0), std::logic_error);
    });
    // clang-format on
    timers.after(0.2, [&] { ++calls; });
    timers.advance(0.2);
    EXPECT_EQ(calls, 2);
}

TEST(Utf8Test, DecodesValidSequences) {
    EXPECT_EQ(Utf8::decode("aé€😀"), (std::u32string{U'a', U'é', U'€', U'\U0001F600'}));
    EXPECT_EQ(Utf8::countCodePoints("aé€😀"), 4U);
}

TEST(Utf8Test, ReplacesInvalidSequences) {
    EXPECT_EQ(Utf8::decode("\xFF"), std::u32string(1, Utf8::kReplacementCharacter));
    EXPECT_EQ(Utf8::decode("\xE2\x82"), std::u32string(1, Utf8::kReplacementCharacter));
    EXPECT_EQ(Utf8::decode("\xC0\x80"), std::u32string(1, Utf8::kReplacementCharacter));
    EXPECT_EQ(Utf8::decode("\xED\xA0\x80"), std::u32string(1, Utf8::kReplacementCharacter));
}

TEST(Utf8Test, ValidatesWellFormedText) {
    EXPECT_TRUE(Utf8::isValid(""));
    EXPECT_TRUE(Utf8::isValid("aé€😀"));
    EXPECT_TRUE(Utf8::isValid("\xEF\xBF\xBD")) << "An encoded replacement character is valid text.";

    for (const std::string_view invalid : {"\xFF", "\xE2\x82", "a\x80", "\xC0\x80", "\xED\xA0\x80", "\xF4\x90\x80\x80", "\xEF\xBF"}) {
        EXPECT_FALSE(Utf8::isValid(invalid));
    }
}

TEST(Utf8Test, ReplacesWhatIsNotUtf8ForTheApisOfTheSystems) {
    EXPECT_EQ(Utf8::toValid(std::string_view("Go\xff on\xc3", 7)), "Go\xEF\xBF\xBD on\xEF\xBF\xBD");
    EXPECT_EQ(Utf8::toValid("over\xc0\xaflong"), "over\xEF\xBF\xBDlong");
    EXPECT_EQ(Utf8::toValid("Olá 😀"), "Olá 😀");
    EXPECT_EQ(Utf8::toValid(std::string_view("a\0b", 3)), std::string("a\0b", 3));
}

TEST(Utf8Test, EncodesEveryLength) {
    std::string text;
    for (const char32_t codePoint : {U'a', U'é', U'€', U'\U0001F600', static_cast<char32_t>(0xD800), static_cast<char32_t>(0x110000)}) {
        Utf8::append(text, codePoint);
    }

    EXPECT_EQ(Utf8::decode(text), (std::u32string{U'a', U'é', U'€', U'\U0001F600', Utf8::kReplacementCharacter, Utf8::kReplacementCharacter}));
}

TEST(JsonBytesTest, RefersToBuffersOnlyThroughIndexesOfZeroOrMore) {
    EXPECT_EQ(JsonBytes::findReference(Json{{JsonBytes::kKey, 2}}), 2U);

    for (const Json& value : {Json{{JsonBytes::kKey, -1}}, Json{{JsonBytes::kKey, "0"}}, Json{{JsonBytes::kKey, 1}, {"name", "photo"}}, Json::array({0})}) {
        EXPECT_FALSE(JsonBytes::findReference(value).has_value()) << value.dump();
    }

    // A value that only looks like a reference is plain JSON, which a check of the buffers and a shift leave as it is.
    Json document = {{"negative", {{JsonBytes::kKey, -1}}}, {"photo", JsonBytes::makeReference(0)}};
    EXPECT_NO_THROW(JsonBytes::validate(document, 1));
    JsonBytes::shift(document, 3);
    EXPECT_EQ(document.at("negative").at(JsonBytes::kKey), -1);
    EXPECT_EQ(JsonBytes::findReference(document.at("photo")), 3U);
}

TEST(JsonNumberTest, WritesFloatsWithTheirShortestDecimalForm) {
    EXPECT_EQ(Json(JsonNumber::fromFloat(0.6F)).dump(), "0.6");
    EXPECT_EQ(Json::array({JsonNumber::fromFloat(0.1F), JsonNumber::fromFloat(-1.25F), JsonNumber::fromFloat(1e-7F), JsonNumber::fromFloat(3.4028235e38F), JsonNumber::fromFloat(1920.0F)}).dump(), "[0.1,-1.25,1e-07,3.4028235e+38,1920.0]");
    EXPECT_EQ(static_cast<float>(JsonNumber::fromFloat(0.3F)), 0.3F);
}

// A number of a document reads as a float only when a float holds it, since converting a larger one is undefined.
TEST(JsonNumberTest, ReadsOnlyTheNumbersThatAFloatHolds) {
    EXPECT_EQ(JsonNumber::toFloat(Json(-3.4e38)), -3.4e38F);
    EXPECT_EQ(JsonNumber::toFloat(Json(7)), 7.0F);
    EXPECT_EQ(JsonNumber::toFloat(Json(JsonNumber::fromFloat(std::numeric_limits<float>::max()))), std::numeric_limits<float>::max());
    EXPECT_EQ(JsonNumber::toFloat(Json(JsonNumber::fromFloat(std::numeric_limits<float>::lowest()))), std::numeric_limits<float>::lowest());

    const Json farthest{{"distance", JsonNumber::fromFloat(std::numeric_limits<float>::max())}};
    EXPECT_EQ(JsonReader(farthest, "The settings").readFloat("distance", 0.0F), std::numeric_limits<float>::max());
    EXPECT_EQ(JsonNumber::toFloat(Json{{"speed", 2.5}}, "speed", 1.0F), 2.5F);
    EXPECT_EQ(JsonNumber::toFloat(Json::object(), "speed", 1.0F), 1.0F);

    try {
        static_cast<void>(JsonNumber::toFloat(Json{{"speed", -1e39}}, "speed", 1.0F));
        FAIL() << "A number past the floats must be refused.";
    } catch (const std::invalid_argument& error) {
        EXPECT_EQ(std::string(error.what()), "The number -1e+39 lies outside the numbers from -3.4028234663853e+38 to 3.4028234663853e+38 that the engine holds.");
    }
}

} // namespace haylen::core
