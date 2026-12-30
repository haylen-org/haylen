#include <gtest/gtest.h>

#include <cmath>
#include <cstdint>
#include <limits>
#include <numbers>
#include <optional>
#include <stdexcept>
#include <string>
#include <vector>

#include "haylen/core/Engine.hpp"
#include "haylen/graphics/Viewport.hpp"
#include "haylen/input/GestureRecognizer.hpp"
#include "haylen/input/Input.hpp"
#include "haylen/platform/Event.hpp"
#include "support/EngineFixture.hpp"

namespace haylen::input {

class GestureTest : public ::testing::Test {
  protected:
    using Names = std::vector<std::string>;

    GestureTest() {
        viewport.update({1920.0F, 1080.0F}, {1920.0F, 1080.0F}, haylen::viewport::ScalingPolicy::Fit);
    }

    void touch(haylen::platform::Event::Type type, std::initializer_list<std::pair<std::uint64_t, haylen::math::Vec2>> points) {
        haylen::platform::Event event;
        event.type = type;
        event.time = clock;
        for (const auto& [id, position] : points) {
            event.touches[event.touchCount++] = {.id = id, .position = position, .changed = true};
        }

        input.handleEvent(event, viewport);
    }

    void mouse(haylen::platform::Event::Type type, haylen::math::Vec2 position) {
        haylen::platform::Event event;
        event.type = type;
        event.time = clock;
        event.position = position;
        input.handleEvent(event, viewport);
    }

    // Lets the clock of the system go on, or back by a negative time, with the input that comes meanwhile in the same frame.
    void pass(double seconds) {
        clock += static_cast<std::uint64_t>(static_cast<std::int64_t>(seconds * 1e9));
    }

    // Runs one frame and returns the names of what was recognized.
    std::vector<std::string> frame(float seconds = 0.05F, float systemInterval = PressSeries::kMouse.interval) {
        pass(seconds);
        input.advance(seconds, clock);
        gestures.setPressTimes({.doubleClickInterval = systemInterval});
        gestures.update(input);
        std::vector<std::string> names;
        for (const Gesture& gesture : gestures.getGestures()) {
            names.emplace_back(gesture.type);
        }

        input.endFrame();
        return names;
    }

    [[nodiscard]] const Gesture& first() const {
        if (gestures.getGestures().empty()) {
            throw std::runtime_error("The frame recognized no gesture.");
        }

        return gestures.getGestures().front();
    }

    haylen::graphics::Viewport viewport;
    Input input;
    GestureRecognizer gestures;
    std::uint64_t clock = 1'000'000'000;
};

TEST_F(GestureTest, RecognizesTapsAndDoubleTaps) {
    touch(haylen::platform::Event::Type::TouchBegan, {{1, {100.0F, 100.0F}}});
    EXPECT_EQ(frame(), Names{});
    touch(haylen::platform::Event::Type::TouchEnded, {{1, {104.0F, 100.0F}}});
    EXPECT_EQ(frame(), Names{"tap"});

    touch(haylen::platform::Event::Type::TouchBegan, {{2, {110.0F, 100.0F}}});
    frame();
    touch(haylen::platform::Event::Type::TouchEnded, {{2, {110.0F, 102.0F}}});
    EXPECT_EQ(frame(), (Names{"tap", "doubleTap"}));
    EXPECT_EQ(gestures.getGestures()[1].position, haylen::math::Vec2(110.0F, 102.0F));

    // A third tap starts a new pair, and a tap that lands and lifts in one frame still counts from where it began.
    touch(haylen::platform::Event::Type::TouchBegan, {{3, {300.0F, 300.0F}}});
    touch(haylen::platform::Event::Type::TouchEnded, {{3, {300.0F, 300.0F}}});
    EXPECT_EQ(frame(), Names{"tap"});

    for (int step = 0; step < 10; ++step) {
        frame();
    }

    touch(haylen::platform::Event::Type::TouchBegan, {{4, {300.0F, 300.0F}}});
    touch(haylen::platform::Event::Type::TouchEnded, {{4, {300.0F, 300.0F}}});
    EXPECT_EQ(frame(), Names{"tap"});
}

// A frame that takes long changes no gesture: the taps count by the times of the system, and what a finger or the mouse does between two frames counts from where it went down.
TEST_F(GestureTest, ReadsTheGesturesOfSlowFramesByTheTimesOfTheSystem) {
    using Type = haylen::platform::Event::Type;
    pass(0.95);
    touch(Type::TouchBegan, {{1, {100.0F, 100.0F}}});
    pass(-0.95);
    EXPECT_EQ(frame(1.0F), Names{}) << "A finger that just landed is no long press.";
    pass(0.05);
    touch(Type::TouchEnded, {{1, {100.0F, 100.0F}}});
    EXPECT_EQ(frame(1.0F), Names{"tap"});

    frame(1.0F);
    touch(Type::TouchBegan, {{2, {100.0F, 100.0F}}});
    pass(0.1);
    touch(Type::TouchEnded, {{2, {100.0F, 100.0F}}});
    pass(0.1);
    touch(Type::TouchBegan, {{3, {100.0F, 100.0F}}});
    pass(0.1);
    touch(Type::TouchEnded, {{3, {100.0F, 100.0F}}});
    EXPECT_EQ(frame(1.0F), (Names{"tap", "tap", "doubleTap"}));

    frame(1.0F);
    touch(Type::TouchBegan, {{4, {100.0F, 100.0F}}});
    touch(Type::TouchMoved, {{4, {400.0F, 100.0F}}});
    touch(Type::TouchEnded, {{4, {100.0F, 100.0F}}});
    EXPECT_EQ(frame(1.0F), Names{}) << "A finger that went away and came back is no tap.";

    mouse(Type::MouseDown, {100.0F, 100.0F});
    pass(0.1);
    mouse(Type::MouseMove, {500.0F, 100.0F});
    mouse(Type::MouseUp, {500.0F, 100.0F});
    EXPECT_EQ(frame(1.0F), Names{"swipe"});
}

// The clicks of the mouse pair within the time that the person set in the system, or within the one of the app, and only in one place.
TEST_F(GestureTest, PairsTheClicksOfTheMouseWithinTheTimeOfTheSystem) {
    struct Case {
        float system = 0.0F;
        std::optional<float> app{};
        float pause = 0.0F;
        float way = 0.0F;
        bool pairs = false;
    };

    const std::vector<Case> cases = {{0.5F, std::nullopt, 0.4F, 2.0F, true}, {0.5F, std::nullopt, 0.4F, 20.0F, false}, {0.5F, std::nullopt, 0.6F, 2.0F, false}, {0.9F, std::nullopt, 0.6F, 2.0F, true}, {0.9F, 0.2F, 0.4F, 2.0F, false}};
    for (const Case& entry : cases) {
        SCOPED_TRACE(::testing::Message() << "system " << entry.system << ", app " << entry.app.value_or(entry.system) << ", pause " << entry.pause << ", way " << entry.way);
        gestures.setSettings({.doubleClickInterval = entry.app});
        frame(5.0F, entry.system);
        mouse(haylen::platform::Event::Type::MouseDown, {100.0F, 100.0F});
        mouse(haylen::platform::Event::Type::MouseUp, {100.0F, 100.0F});
        ASSERT_EQ(frame(0.01F, entry.system), Names{"tap"});

        frame(entry.pause, entry.system);
        const haylen::math::Vec2 second{100.0F + entry.way, 100.0F};
        mouse(haylen::platform::Event::Type::MouseMove, second);
        mouse(haylen::platform::Event::Type::MouseDown, second);
        mouse(haylen::platform::Event::Type::MouseUp, second);
        EXPECT_EQ(frame(0.01F, entry.system), (entry.pairs ? Names{"tap", "doubleTap"} : Names{"tap"}));
    }
}

// A finger holds and taps twice within the times of the system, which the person sets for the hands, unless the app names its own.
TEST_F(GestureTest, HoldsAFingerForTheTimesOfTheSystem) {
    gestures.setPressTimes({.doubleTapInterval = 0.8F, .longPressDuration = 1.5F});
    EXPECT_EQ(gestures.getSettings().longPressDuration, 1.5F);
    EXPECT_EQ(gestures.getSettings().getPressSeries().finger.interval, 0.8F);

    gestures.setSettings({.doubleTapInterval = 0.2F, .longPressDuration = 0.25F});
    EXPECT_EQ(gestures.getSettings().longPressDuration, 0.25F);
    EXPECT_EQ(gestures.getSettings().getPressSeries().finger.interval, 0.2F);
    EXPECT_FALSE(gestures.getAppSettings().doubleClickInterval.has_value());
}

TEST_F(GestureTest, CancelledPressesNeverEndAsGestures) {
    touch(haylen::platform::Event::Type::TouchBegan, {{1, {100.0F, 100.0F}}});
    frame();
    touch(haylen::platform::Event::Type::TouchCancelled, {{1, {100.0F, 100.0F}}});
    EXPECT_EQ(frame(), Names{});

    // Losing focus releases the held button and cancels the fingers, which the player never lifted.
    mouse(haylen::platform::Event::Type::MouseDown, {50.0F, 60.0F});
    frame();
    input.releaseAll();
    gestures.cancel();
    EXPECT_EQ(frame(), Names{});

    touch(haylen::platform::Event::Type::TouchBegan, {{2, {100.0F, 100.0F}}});
    frame();
    input.releaseAll();
    gestures.cancel();
    EXPECT_EQ(frame(), Names{});
}

TEST_F(GestureTest, AReusedTouchIdStartsANewPointer) {
    touch(haylen::platform::Event::Type::TouchBegan, {{1, {100.0F, 100.0F}}});
    frame();
    touch(haylen::platform::Event::Type::TouchEnded, {{1, {100.0F, 100.0F}}});
    touch(haylen::platform::Event::Type::TouchBegan, {{1, {600.0F, 100.0F}}});
    EXPECT_EQ(frame(), Names{"tap"});
    EXPECT_EQ(first().position, haylen::math::Vec2(100.0F, 100.0F));

    touch(haylen::platform::Event::Type::TouchEnded, {{1, {600.0F, 100.0F}}});
    EXPECT_EQ(frame(), Names{"tap"});
    EXPECT_EQ(first().position, haylen::math::Vec2(600.0F, 100.0F));
}

TEST_F(GestureTest, RecognizesLongPressesAndSwipes) {
    touch(haylen::platform::Event::Type::TouchBegan, {{1, {100.0F, 100.0F}}});
    Names seen;
    for (int step = 0; step < 14; ++step) {
        for (const std::string& name : frame()) {
            seen.push_back(name);
        }
    }

    EXPECT_EQ(seen, Names{"longPress"});
    touch(haylen::platform::Event::Type::TouchEnded, {{1, {100.0F, 100.0F}}});
    EXPECT_EQ(frame(), Names{});

    touch(haylen::platform::Event::Type::TouchBegan, {{2, {100.0F, 100.0F}}});
    frame();
    touch(haylen::platform::Event::Type::TouchMoved, {{2, {220.0F, 110.0F}}});
    frame();
    touch(haylen::platform::Event::Type::TouchEnded, {{2, {300.0F, 120.0F}}});
    EXPECT_EQ(frame(), Names{"swipe"});
    EXPECT_EQ(first().delta, haylen::math::Vec2(200.0F, 20.0F));

    touch(haylen::platform::Event::Type::TouchBegan, {{3, {100.0F, 100.0F}}});

    for (int step = 0; step < 12; ++step) {
        frame();
    }

    touch(haylen::platform::Event::Type::TouchEnded, {{3, {400.0F, 100.0F}}});
    EXPECT_EQ(frame(), Names{});
}

TEST_F(GestureTest, AFingerThatTravelsAndComesBackNeverTaps) {
    touch(haylen::platform::Event::Type::TouchBegan, {{1, {0.0F, 0.0F}}});
    frame();
    touch(haylen::platform::Event::Type::TouchMoved, {{1, {40.0F, 0.0F}}});
    frame();
    touch(haylen::platform::Event::Type::TouchEnded, {{1, {0.0F, 0.0F}}});
    EXPECT_EQ(frame(), Names{});

    touch(haylen::platform::Event::Type::TouchBegan, {{2, {0.0F, 0.0F}}});
    frame();
    touch(haylen::platform::Event::Type::TouchMoved, {{2, {40.0F, 0.0F}}});
    frame();
    touch(haylen::platform::Event::Type::TouchMoved, {{2, {0.0F, 0.0F}}});
    Names seen;
    for (int step = 0; step < 12; ++step) {
        for (const std::string& name : frame()) {
            seen.push_back(name);
        }
    }

    EXPECT_EQ(seen, Names{}) << "A finger that travelled never long presses.";
    touch(haylen::platform::Event::Type::TouchEnded, {{2, {0.0F, 0.0F}}});
    frame();

    mouse(haylen::platform::Event::Type::MouseDown, {0.0F, 0.0F});
    frame();
    mouse(haylen::platform::Event::Type::MouseMove, {40.0F, 0.0F});
    frame();
    mouse(haylen::platform::Event::Type::MouseUp, {0.0F, 0.0F});
    EXPECT_EQ(frame(), Names{});
}

TEST_F(GestureTest, RecognizesPinches) {
    touch(haylen::platform::Event::Type::TouchBegan, {{1, {100.0F, 100.0F}}, {2, {200.0F, 100.0F}}});
    EXPECT_EQ(frame(), Names{});
    touch(haylen::platform::Event::Type::TouchMoved, {{2, {300.0F, 100.0F}}});
    EXPECT_EQ(frame(), Names{"pinch"});
    EXPECT_FLOAT_EQ(first().scale, 2.0F);
    EXPECT_EQ(first().position, haylen::math::Vec2(200.0F, 100.0F));
    EXPECT_EQ(frame(), Names{});
    touch(haylen::platform::Event::Type::TouchEnded, {{1, {100.0F, 100.0F}}, {2, {300.0F, 100.0F}}});
    EXPECT_EQ(frame(), Names{});
}

TEST_F(GestureTest, TurnsAndMovesAPinchWithItsFingers) {
    touch(haylen::platform::Event::Type::TouchBegan, {{2, {200.0F, 100.0F}}, {1, {100.0F, 100.0F}}});
    frame();
    touch(haylen::platform::Event::Type::TouchMoved, {{1, {150.0F, 150.0F}}, {2, {150.0F, 250.0F}}});
    EXPECT_EQ(frame(), Names{"pinch"});
    EXPECT_NEAR(first().rotation, std::numbers::pi_v<float> * 0.5F, 1.0e-5F);
    EXPECT_FLOAT_EQ(first().scale, 1.0F);
    EXPECT_EQ(first().position, haylen::math::Vec2(150.0F, 200.0F));
    EXPECT_EQ(first().delta, haylen::math::Vec2(0.0F, 100.0F));

    touch(haylen::platform::Event::Type::TouchMoved, {{1, {200.0F, 100.0F}}, {2, {100.0F, 100.0F}}});
    frame();
    EXPECT_NEAR(std::abs(first().rotation), std::numbers::pi_v<float>, 1.0e-5F);
    EXPECT_EQ(first().delta, haylen::math::Vec2(0.0F, 0.0F));
}

// The two fingers of a simulator meet in one point, where they have no spread to divide by and no direction to turn from.
TEST_F(GestureTest, KeepsThePinchOfFingersThatMeet) {
    touch(haylen::platform::Event::Type::TouchBegan, {{1, {100.0F, 100.0F}}, {2, {100.0F, 200.0F}}});
    frame();
    touch(haylen::platform::Event::Type::TouchMoved, {{2, {100.0F, 150.0F}}});
    frame();
    touch(haylen::platform::Event::Type::TouchMoved, {{1, {120.0F, 150.0F}}, {2, {120.0F, 150.0F}}});
    EXPECT_EQ(frame(), Names{"pinch"});
    EXPECT_FLOAT_EQ(first().scale, 0.5F);
    EXPECT_FLOAT_EQ(first().rotation, 0.0F);
    EXPECT_EQ(first().delta, haylen::math::Vec2(20.0F, 0.0F));
    touch(haylen::platform::Event::Type::TouchEnded, {{1, {120.0F, 150.0F}}, {2, {120.0F, 150.0F}}});
    frame();

    // Fingers that land in one point pinch from the moment they part.
    touch(haylen::platform::Event::Type::TouchBegan, {{3, {100.0F, 100.0F}}, {4, {100.0F, 100.0F}}});
    frame();
    touch(haylen::platform::Event::Type::TouchMoved, {{4, {150.0F, 100.0F}}});
    EXPECT_EQ(frame(), Names{"pinch"});
    EXPECT_FLOAT_EQ(first().scale, 1.0F);
    touch(haylen::platform::Event::Type::TouchMoved, {{4, {200.0F, 100.0F}}});
    frame();
    EXPECT_FLOAT_EQ(first().scale, 2.0F);

    // A finger that takes the place of another one within a frame spreads from where it landed.
    touch(haylen::platform::Event::Type::TouchEnded, {{4, {200.0F, 100.0F}}});
    touch(haylen::platform::Event::Type::TouchBegan, {{5, {500.0F, 100.0F}}});
    frame();
    touch(haylen::platform::Event::Type::TouchMoved, {{5, {300.0F, 100.0F}}});
    frame();
    EXPECT_FLOAT_EQ(first().scale, 0.5F);
}

TEST_F(GestureTest, TreatsTheMouseAsOneFinger) {
    mouse(haylen::platform::Event::Type::MouseDown, {50.0F, 60.0F});
    frame();
    mouse(haylen::platform::Event::Type::MouseUp, {50.0F, 60.0F});
    EXPECT_EQ(frame(), Names{"tap"});
    EXPECT_EQ(first().position, haylen::math::Vec2(50.0F, 60.0F));

    gestures.setSettings({.mouse = false});
    EXPECT_FALSE(gestures.getSettings().mouse);
    mouse(haylen::platform::Event::Type::MouseDown, {50.0F, 60.0F});
    frame();
    mouse(haylen::platform::Event::Type::MouseUp, {50.0F, 60.0F});
    EXPECT_EQ(frame(), Names{});
}

TEST_F(GestureTest, RejectsSettingsThatAreNegativeOrNotFinite) {
    EXPECT_THROW(gestures.setSettings({.longPressDuration = -0.5F}), std::invalid_argument);
    EXPECT_THROW(gestures.setSettings({.doubleTapDistance = std::numeric_limits<float>::infinity()}), std::invalid_argument);
    EXPECT_THROW(GestureRecognizer({.tapMaxDuration = std::numeric_limits<float>::quiet_NaN()}), std::invalid_argument);
    EXPECT_EQ(gestures.getSettings().longPressDuration, 0.5F);
}

TEST(GestureEngineTest, FocusLossDropsTheHeldPress) {
    test::EngineFixture fixture;
    haylen::core::Engine& engine = fixture.engine();
    engine.handleEvent({.type = haylen::platform::Event::Type::MouseDown, .position = {400.0F, 300.0F}});
    fixture.frames(1);
    engine.handleEvent({.type = haylen::platform::Event::Type::FocusLost});
    fixture.frames(1);
    EXPECT_TRUE(engine.getService<input::GestureRecognizer>().getGestures().empty());
}

} // namespace haylen::input
