#include <gtest/gtest.h>

#include <array>
#include <cstddef>
#include <cstdint>

#include "haylen/core/Engine.hpp"
#include "haylen/input/Input.hpp"
#include "haylen/platform/Event.hpp"
#include "platform/ReturnHold.hpp"
#include "platform/headless/HeadlessDevice.hpp"
#include "support/EngineFixture.hpp"

namespace haylen::platform {

class ReturnHoldTest : public ::testing::Test {
  protected:
    static Event key(Event::Type type) {
        return {.type = type, .key = input::Key::Escape};
    }

    static Event touch(Event::Type type, std::uint64_t id, math::Vec2 position) {
        Event event{.type = type, .touchCount = 1};
        event.touches[0] = {.id = id, .position = position, .changed = true};
        return event;
    }

    // Holds or lets go of one button of the first gamepad, which the input of the frame then reports.
    void press(input::GamepadButton button, bool down) {
        gamepads[0].connected = true;
        gamepads[0].buttons[static_cast<std::size_t>(button)] = down;
        input.updateGamepads(gamepads);
    }

    // Advances the hold in steps of a frame for the seconds, and returns whether any step completed it.
    bool hold(float seconds) {
        bool completed = false;
        for (float elapsed = 0.0F; elapsed < seconds; elapsed += kFrame) {
            completed = returnHold.update(kFrame, input) || completed;
        }

        return completed;
    }

    static constexpr float kFrame = 1.0F / 60.0F;
    ReturnHold returnHold;
    input::Input input;
    std::array<input::GamepadState, 2> gamepads{};
};

TEST_F(ReturnHoldTest, CompletesOnceForEscapeHeldForTheWholeHold) {
    returnHold.handleEvent(key(Event::Type::KeyDown), 1.0F);
    EXPECT_FALSE(hold(ReturnHold::kSeconds - 0.1F));
    EXPECT_GT(returnHold.getProgress(), 0.8F);
    EXPECT_TRUE(hold(0.2F));
    EXPECT_FALSE(hold(1.0F));

    // A release starts the next hold from nothing.
    returnHold.handleEvent(key(Event::Type::KeyUp), 1.0F);
    EXPECT_FALSE(hold(0.1F));
    EXPECT_EQ(returnHold.getProgress(), 0.0F);
}

TEST_F(ReturnHoldTest, IgnoresShortPressesAndKeysThatAWindowStoppedHearing) {
    for (int press = 0; press < 5; ++press) {
        returnHold.handleEvent(key(Event::Type::KeyDown), 1.0F);
        EXPECT_FALSE(hold(0.5F));
        returnHold.handleEvent(key(Event::Type::KeyUp), 1.0F);
        EXPECT_FALSE(hold(0.1F));
    }

    returnHold.handleEvent(key(Event::Type::KeyDown), 1.0F);
    returnHold.cancel();
    EXPECT_FALSE(hold(ReturnHold::kSeconds * 2.0F));
}

// The play and pause button of a TV remote presses the key "pause", whose hold leaves too, since the Apple TV takes a hold of Menu to its Home screen.
TEST_F(ReturnHoldTest, CompletesForPlayAndPauseOfATvRemoteHeld) {
    returnHold.handleEvent({.type = Event::Type::KeyDown, .key = input::Key::Pause}, 1.0F);
    EXPECT_TRUE(hold(ReturnHold::kSeconds + 0.1F));
    returnHold.handleEvent({.type = Event::Type::KeyUp, .key = input::Key::Pause}, 1.0F);
    EXPECT_FALSE(hold(ReturnHold::kSeconds + 0.1F));
}

// Menu and Options of a gamepad, its Start and Select buttons, leave only while both stay down.
TEST_F(ReturnHoldTest, CompletesForMenuAndOptionsOfAGamepadHeldTogether) {
    input.updateGamepads(gamepads);
    press(input::GamepadButton::Start, true);
    press(input::GamepadButton::Back, true);
    EXPECT_FALSE(hold(ReturnHold::kSeconds * 0.5F));
    EXPECT_GT(returnHold.getProgress(), 0.0F);

    // Letting go of one of the two ends the hold, and the next one starts from nothing.
    press(input::GamepadButton::Back, false);
    EXPECT_FALSE(hold(ReturnHold::kSeconds * 2.0F));
    EXPECT_EQ(returnHold.getProgress(), 0.0F);

    press(input::GamepadButton::Back, true);
    EXPECT_FALSE(hold(ReturnHold::kSeconds * 0.5F));
    EXPECT_TRUE(hold(ReturnHold::kSeconds * 0.6F));
}

// A back button alone is a button of the app, such as B or Circle that a game jumps or cancels with, so holding it never fills the hold while the gesture `back` is off, as it is by default.
TEST_F(ReturnHoldTest, IgnoresABackButtonHeldAlone) {
    input.updateGamepads(gamepads);
    for (const input::GamepadButton button : {input::GamepadButton::Back, input::GamepadButton::Start, input::GamepadButton::East}) {
        press(button, true);
        EXPECT_FALSE(hold(ReturnHold::kSeconds * 2.0F));
        EXPECT_EQ(returnHold.getProgress(), 0.0F);
        press(button, false);
    }

    // The back button of the platform reaches the app as escape, such as the Menu button of the Apple TV remote, which B and Circle of a gamepad press there.
    returnHold.handleEvent({.type = Event::Type::KeyDown, .key = input::Key::Escape, .fromBackButton = true}, 1.0F);
    EXPECT_FALSE(hold(ReturnHold::kSeconds * 2.0F));
}

// A gesture that is off is plain input of the app, and the back button of a TV remote, off by default, fills the hold once it is on, while a back that reaches the app as one press never does.
TEST_F(ReturnHoldTest, CountsOnlyTheGesturesThatAreOn) {
    returnHold.setGestures({.escape = false, .back = true});
    returnHold.handleEvent(key(Event::Type::KeyDown), 1.0F);
    EXPECT_FALSE(hold(ReturnHold::kSeconds * 2.0F));
    returnHold.handleEvent(key(Event::Type::KeyUp), 1.0F);

    returnHold.handleEvent({.type = Event::Type::KeyDown, .key = input::Key::Escape, .fromBackButton = true}, 1.0F);
    returnHold.handleEvent({.type = Event::Type::KeyUp, .key = input::Key::Escape, .fromBackButton = true}, 1.0F);
    EXPECT_FALSE(hold(ReturnHold::kSeconds * 2.0F));

    returnHold.handleEvent({.type = Event::Type::KeyDown, .key = input::Key::Escape, .fromBackButton = true}, 1.0F);
    EXPECT_TRUE(hold(ReturnHold::kSeconds + 0.1F));
}

// The two buttons of the combination belong to one gamepad, so two players who each hold one never leave.
TEST_F(ReturnHoldTest, IgnoresTheCombinationSplitBetweenTwoGamepads) {
    gamepads[1].connected = true;
    input.updateGamepads(gamepads);
    gamepads[1].buttons[static_cast<std::size_t>(input::GamepadButton::Back)] = true;
    press(input::GamepadButton::Start, true);
    EXPECT_FALSE(hold(ReturnHold::kSeconds * 2.0F));
}

TEST_F(ReturnHoldTest, CompletesOnlyForThreeFingersHeldStill) {
    for (std::uint64_t id = 1; id <= 2; ++id) {
        returnHold.handleEvent(touch(Event::Type::TouchBegan, id, {100.0F * static_cast<float>(id), 100.0F}), 2.0F);
    }

    EXPECT_FALSE(hold(ReturnHold::kSeconds * 2.0F));

    // A finger that travels past the slop at the scale of the screen turns the hold into a gesture of the app.
    returnHold.handleEvent(touch(Event::Type::TouchBegan, 3, {300.0F, 100.0F}), 2.0F);
    returnHold.handleEvent(touch(Event::Type::TouchMoved, 3, {300.0F + ReturnHold::kFingerTravel * 1.5F, 100.0F}), 2.0F);
    EXPECT_FALSE(hold(0.5F));
    returnHold.handleEvent(touch(Event::Type::TouchMoved, 3, {300.0F + ReturnHold::kFingerTravel * 2.5F, 100.0F}), 2.0F);
    EXPECT_FALSE(hold(ReturnHold::kSeconds * 2.0F));

    returnHold.handleEvent(touch(Event::Type::TouchEnded, 3, {}), 2.0F);
    returnHold.handleEvent(touch(Event::Type::TouchBegan, 4, {300.0F, 100.0F}), 2.0F);
    EXPECT_TRUE(hold(ReturnHold::kSeconds + 0.1F));
}

// Only an app that another app launched leaves through the hold, which every other app hears as plain input.
TEST(ReturnHoldPluginTest, LeavesOnlyALaunchedApp) {
    test::EngineFixture fixture;
    fixture.engine().handleEvent({.type = Event::Type::KeyDown, .key = input::Key::Escape});
    fixture.frames(120);
    EXPECT_TRUE(fixture.engine().isRunning());

    fixture.engine().handleEvent({.type = Event::Type::KeyUp, .key = input::Key::Escape});
    fixture.launch({{"haylen.json", R"({"name": "Guest", "identifier": "com.haylen.app.guest"})"}});
    fixture.engine().handleEvent({.type = Event::Type::KeyDown, .key = input::Key::Escape});
    fixture.frames(60);
    EXPECT_TRUE(fixture.engine().isLaunched());
    fixture.frames(60);
    EXPECT_FALSE(fixture.engine().isLaunched());
    EXPECT_TRUE(fixture.engine().isRunning());
}

// The launched app turns off a gesture that its input needs, such as a game whose held Escape aims, and turns on another.
TEST(ReturnHoldPluginTest, FollowsTheGesturesOfTheLaunchedApp) {
    test::EngineFixture fixture;
    fixture.launch({{"haylen.json", R"({"name": "Guest", "identifier": "com.haylen.app.guest", "input": {"returnHold": {"escape": false, "back": true}}})"}});
    fixture.engine().handleEvent({.type = Event::Type::KeyDown, .key = input::Key::Escape});
    fixture.frames(180);
    EXPECT_TRUE(fixture.engine().isLaunched());

    fixture.engine().handleEvent({.type = Event::Type::KeyUp, .key = input::Key::Escape});
    fixture.engine().handleEvent({.type = Event::Type::KeyDown, .key = input::Key::Escape, .fromBackButton = true});
    fixture.frames(120);
    EXPECT_FALSE(fixture.engine().isLaunched());
}

// A launched app leaves for Menu and Options held together on a gamepad, and a back button held alone stays a button of the app.
TEST(ReturnHoldPluginTest, LeavesALaunchedAppForTheGamepadCombination) {
    test::EngineFixture fixture;
    fixture.launch({{"haylen.json", R"({"name": "Guest", "identifier": "com.haylen.app.guest"})"}});
    // The launched app plays its first frame before the buttons go down, since a new app hides the buttons that it finds held until they are let go.
    fixture.frames(1);

    input::GamepadState gamepad{.connected = true};
    gamepad.buttons[static_cast<std::size_t>(input::GamepadButton::Back)] = true;
    fixture.device().setGamepad(0, gamepad);
    fixture.frames(120);
    EXPECT_TRUE(fixture.engine().isLaunched());

    gamepad.buttons[static_cast<std::size_t>(input::GamepadButton::Start)] = true;
    fixture.device().setGamepad(0, gamepad);
    fixture.frames(60);
    EXPECT_TRUE(fixture.engine().isLaunched());
    fixture.frames(60);
    EXPECT_FALSE(fixture.engine().isLaunched());
}

} // namespace haylen::platform
