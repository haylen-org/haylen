#include <gtest/gtest.h>

#include <array>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <stdexcept>
#include <string>

#include "haylen/graphics/Viewport.hpp"
#include "haylen/input/ActionMap.hpp"
#include "haylen/input/Input.hpp"
#include "haylen/input/VirtualInput.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/platform/Event.hpp"
#include "input/InputFixture.hpp"

namespace haylen::input {

class InputTest : public InputFixture {};

TEST_F(InputTest, KeyboardEdgesSurviveATapWithinOneFrame) {
    Input input;
    const haylen::graphics::Viewport viewport = makeIdentityViewport();

    input.handleEvent(makeKeyEvent(haylen::platform::Event::Type::KeyDown, Key::Space), viewport);
    input.handleEvent(makeKeyEvent(haylen::platform::Event::Type::KeyUp, Key::Space), viewport);
    EXPECT_TRUE(input.isKeyPressed(Key::Space));
    EXPECT_TRUE(input.isKeyReleased(Key::Space));
    EXPECT_FALSE(input.isKeyDown(Key::Space));
    EXPECT_TRUE(input.isAnyKeyPressed());

    input.endFrame();
    EXPECT_FALSE(input.isKeyPressed(Key::Space));
    EXPECT_FALSE(input.isAnyKeyPressed());

    input.handleEvent(makeKeyEvent(haylen::platform::Event::Type::KeyDown, Key::A), viewport);
    input.endFrame();
    input.handleEvent(makeKeyEvent(haylen::platform::Event::Type::KeyDown, Key::A, true), viewport);
    EXPECT_TRUE(input.isKeyDown(Key::A));
    EXPECT_FALSE(input.isKeyPressed(Key::A));
    EXPECT_FALSE(input.isKeyDown(static_cast<Key>(9999)));
    EXPECT_FALSE(input.isKeyPressed(static_cast<Key>(9999)));
    EXPECT_FALSE(input.isKeyReleased(static_cast<Key>(9999)));
}

TEST_F(InputTest, TextModifiersAndFocusLoss) {
    Input input;
    const haylen::graphics::Viewport viewport = makeIdentityViewport();

    haylen::platform::Event character;
    character.type = haylen::platform::Event::Type::Character;
    character.character = U'é';
    input.handleEvent(character, viewport);
    ASSERT_EQ(input.getText().size(), 1U);
    EXPECT_EQ(input.getText()[0], U'é');

    haylen::platform::Event shift = makeKeyEvent(haylen::platform::Event::Type::KeyDown, Key::LeftShift);
    shift.modifiers = {.shift = true};
    input.handleEvent(shift, viewport);
    EXPECT_EQ(input.getModifiers(), (KeyModifiers{.shift = true}));

    input.handleEvent(makeMouseEvent(haylen::platform::Event::Type::MouseDown, MouseButton::Left), viewport);
    input.releaseAll();
    EXPECT_FALSE(input.isKeyDown(Key::LeftShift));
    EXPECT_TRUE(input.isKeyReleased(Key::LeftShift));
    EXPECT_EQ(input.getModifiers(), KeyModifiers{});
    EXPECT_FALSE(input.isMouseDown(MouseButton::Left));
    EXPECT_TRUE(input.isMouseReleased(MouseButton::Left));

    input.endFrame();
    EXPECT_TRUE(input.getText().empty());
}

TEST_F(InputTest, MouseIsReportedInDesignCoordinates) {
    Input input;
    haylen::graphics::Viewport viewport;
    viewport.update(haylen::math::Vec2(960.0F, 540.0F), haylen::math::Vec2(1920.0F, 1080.0F), haylen::viewport::ScalingPolicy::Fit);

    haylen::platform::Event move;
    move.type = haylen::platform::Event::Type::MouseMove;
    move.position = haylen::math::Vec2(480.0F, 270.0F);
    input.handleEvent(move, viewport);
    EXPECT_EQ(input.getMousePosition(), haylen::math::Vec2(960.0F, 540.0F));
    EXPECT_EQ(input.getMouseFramebufferPosition(), haylen::math::Vec2(480.0F, 270.0F));
    EXPECT_EQ(input.getMouseDelta(), haylen::math::Vec2{}) << "The pointer arrives without moving.";
    EXPECT_TRUE(input.isMouseInside());

    move.position = haylen::math::Vec2(485.0F, 270.0F);
    input.handleEvent(move, viewport);
    EXPECT_EQ(input.getMouseDelta(), haylen::math::Vec2(10.0F, 0.0F));
    move.position = haylen::math::Vec2(490.0F, 270.0F);
    move.delta = haylen::math::Vec2(5.0F, 0.0F);
    input.handleEvent(move, viewport);
    EXPECT_EQ(input.getMouseDelta(), haylen::math::Vec2(20.0F, 0.0F));

    haylen::platform::Event scroll;
    scroll.type = haylen::platform::Event::Type::MouseScroll;
    scroll.scroll = haylen::math::Vec2(0.0F, 2.0F);
    input.handleEvent(scroll, viewport);
    EXPECT_EQ(input.getMouseScroll(), haylen::math::Vec2(0.0F, 2.0F));

    // A trackpad counts every forty points it moves as a step of a wheel.
    scroll.scroll = haylen::math::Vec2(-20.0F, 120.0F);
    scroll.preciseScroll = true;
    input.handleEvent(scroll, viewport);
    EXPECT_EQ(input.getMouseScroll(), haylen::math::Vec2(-0.5F, 5.0F));
    EXPECT_THROW(input.setScrollSpeed(0.0F), std::invalid_argument);
    EXPECT_THROW(input.setScrollSpeed(std::numeric_limits<float>::infinity()), std::invalid_argument);
    input.setScrollSpeed(2.0F);
    EXPECT_EQ(input.getScrollSpeed(), 2.0F);

    input.handleEvent(makeMouseEvent(haylen::platform::Event::Type::MouseDown, MouseButton::Right), viewport);
    EXPECT_TRUE(input.isMousePressed(MouseButton::Right));
    EXPECT_TRUE(input.isMouseDown(MouseButton::Right));
    input.handleEvent(makeMouseEvent(haylen::platform::Event::Type::MouseUp, MouseButton::Right), viewport);
    EXPECT_TRUE(input.isMouseReleased(MouseButton::Right));

    haylen::platform::Event leave;
    leave.type = haylen::platform::Event::Type::MouseLeave;
    input.handleEvent(leave, viewport);
    EXPECT_FALSE(input.isMouseInside());
    leave.type = haylen::platform::Event::Type::MouseEnter;
    input.handleEvent(leave, viewport);
    EXPECT_TRUE(input.isMouseInside());

    input.endFrame();
    EXPECT_EQ(input.getMouseDelta(), haylen::math::Vec2{});
    EXPECT_EQ(input.getMouseScroll(), haylen::math::Vec2{});
    EXPECT_EQ(input.getLastDevice(), InputDevice::KeyboardMouse);
}

// A window that changes moves the pointers that keep still, so the mouse and each finger tell whether they reported their place in it, and the first report counts as no move.
TEST_F(InputTest, TellsWhichPointersReportedTheirPlaceSinceTheWindowChanged) {
    Input input;
    haylen::graphics::Viewport viewport = makeIdentityViewport();
    input.handleEvent(makeMouseEvent(haylen::platform::Event::Type::MouseMove, MouseButton::Left, {300.0F, 200.0F}), viewport);
    input.handleEvent(makeTouchEvent(haylen::platform::Event::Type::TouchBegan, 1, {100.0F, 200.0F}), viewport);
    input.handleEvent(makeTouchEvent(haylen::platform::Event::Type::TouchBegan, 2, {500.0F, 600.0F}), viewport);
    EXPECT_TRUE(input.isMouseReported() && touchOf(input, 1).reported && touchOf(input, 2).reported);

    const haylen::graphics::Viewport before = viewport;
    viewport.update({1080.0F, 1920.0F}, {1080.0F, 1920.0F}, haylen::viewport::ScalingPolicy::Fit);
    input.followViewport(before, viewport);
    EXPECT_FALSE(input.isMouseReported() || touchOf(input, 1).reported || touchOf(input, 2).reported);

    input.handleEvent(makeTouchEvent(haylen::platform::Event::Type::TouchMoved, 1, {880.0F, 100.0F}), viewport);
    EXPECT_TRUE(touchOf(input, 1).reported);
    EXPECT_FALSE(touchOf(input, 2).reported);
    EXPECT_EQ(touchOf(input, 1).position, touchOf(input, 1).previousPosition);
    input.handleEvent(makeTouchEvent(haylen::platform::Event::Type::TouchMoved, 1, {890.0F, 100.0F}), viewport);
    EXPECT_EQ(touchOf(input, 1).position - touchOf(input, 1).previousPosition, haylen::math::Vec2(10.0F, 0.0F));

    input.handleEvent(makeMouseEvent(haylen::platform::Event::Type::MouseMove, MouseButton::Left, {880.0F, 300.0F}), viewport);
    EXPECT_TRUE(input.isMouseReported());
    EXPECT_EQ(input.getMouseDelta(), haylen::math::Vec2{});
}

TEST_F(InputTest, RawMovementOfALockedMouseKeepsTheCountsOfTheDevice) {
    Input input;
    haylen::graphics::Viewport viewport;
    viewport.update(haylen::math::Vec2(960.0F, 540.0F), haylen::math::Vec2(1920.0F, 1080.0F), haylen::viewport::ScalingPolicy::Fit);

    haylen::platform::Event move;
    move.type = haylen::platform::Event::Type::MouseMove;
    move.position = haylen::math::Vec2(480.0F, 270.0F);
    move.delta = haylen::math::Vec2(6.0F, 2.0F);
    move.rawDelta = haylen::math::Vec2(4.0F, -1.0F);
    input.handleEvent(move, viewport);
    input.handleEvent(move, viewport);
    EXPECT_EQ(input.getMouseDelta(), haylen::math::Vec2(24.0F, 8.0F)) << "The delta follows the design.";
    EXPECT_EQ(input.getMouseRawDelta(), haylen::math::Vec2(8.0F, -2.0F)) << "The raw delta keeps the counts of the device.";

    input.endFrame();
    EXPECT_EQ(input.getMouseRawDelta(), haylen::math::Vec2{});
}

// A finger lands between two frames, so an app of twenty frames a second reads in the first one how long ago it landed, neither nothing nor the whole frame.
TEST_F(InputTest, CountsTheTimeOfATouchFromTheMomentThatTheSystemFeltIt) {
    using Type = haylen::platform::Event::Type;
    Input input;
    const haylen::graphics::Viewport viewport = makeIdentityViewport();
    constexpr std::uint64_t kFrame = 1'000'000'000;
    constexpr std::uint64_t kMillisecond = 1'000'000;
    haylen::platform::Event landed = makeTouchEvent(Type::TouchBegan, 1, {10.0F, 10.0F});
    landed.time = kFrame - 10 * kMillisecond;
    input.handleEvent(landed, viewport);
    input.advance(0.05F, kFrame);
    EXPECT_FLOAT_EQ(touchOf(input, 1).duration, 0.01F);
    input.endFrame();
    input.advance(0.05F, kFrame + 50 * kMillisecond);
    EXPECT_FLOAT_EQ(touchOf(input, 1).duration, 0.06F);

    haylen::platform::Event lifted = makeTouchEvent(Type::TouchEnded, 1, {10.0F, 10.0F});
    lifted.time = kFrame + 58 * kMillisecond;
    input.handleEvent(lifted, viewport);
    input.advance(0.05F, kFrame + 100 * kMillisecond);
    EXPECT_FLOAT_EQ(touchOf(input, 1).duration, 0.068F);
    input.endFrame();

    haylen::platform::Event quick = makeTouchEvent(Type::TouchBegan, 2, {10.0F, 10.0F});
    quick.time = kFrame + 110 * kMillisecond;
    input.handleEvent(quick, viewport);
    quick = makeTouchEvent(Type::TouchEnded, 2, {10.0F, 10.0F});
    quick.time = kFrame + 118 * kMillisecond;
    input.handleEvent(quick, viewport);
    input.advance(0.05F, kFrame + 150 * kMillisecond);
    EXPECT_FLOAT_EQ(touchOf(input, 2).duration, 0.008F);
}

TEST_F(InputTest, TouchesMoveThroughPhases) {
    Input input;
    const haylen::graphics::Viewport viewport = makeIdentityViewport();

    input.handleEvent(makeTouchEvent(haylen::platform::Event::Type::TouchBegan, 1, haylen::math::Vec2(10.0F, 10.0F)), viewport);
    input.handleEvent(makeTouchEvent(haylen::platform::Event::Type::TouchBegan, 1, haylen::math::Vec2(10.0F, 10.0F)), viewport);
    ASSERT_EQ(input.getTouches().size(), 1U);
    EXPECT_EQ(input.getTouches()[0].phase, TouchPhase::Began);
    EXPECT_EQ(input.getLastDevice(), InputDevice::Touch);

    input.handleEvent(makeTouchEvent(haylen::platform::Event::Type::TouchMoved, 1, haylen::math::Vec2(20.0F, 10.0F)), viewport);
    EXPECT_EQ(touchOf(input, 1).phase, TouchPhase::Began);
    input.advance(0.5F);
    input.endFrame();
    EXPECT_EQ(touchOf(input, 1).phase, TouchPhase::Stationary);

    input.handleEvent(makeTouchEvent(haylen::platform::Event::Type::TouchMoved, 1, haylen::math::Vec2(30.0F, 10.0F)), viewport);
    EXPECT_EQ(touchOf(input, 1).phase, TouchPhase::Moved);
    EXPECT_EQ(touchOf(input, 1).previousPosition, haylen::math::Vec2(20.0F, 10.0F));
    EXPECT_EQ(touchOf(input, 1).startPosition, haylen::math::Vec2(10.0F, 10.0F));

    input.handleEvent(makeTouchEvent(haylen::platform::Event::Type::TouchMoved, 5, haylen::math::Vec2(0.0F, 0.0F)), viewport);
    EXPECT_EQ(input.findTouch(5), nullptr);

    input.handleEvent(makeTouchEvent(haylen::platform::Event::Type::TouchEnded, 1, haylen::math::Vec2(30.0F, 10.0F)), viewport);
    EXPECT_EQ(touchOf(input, 1).phase, TouchPhase::Ended);
    input.endFrame();
    EXPECT_TRUE(input.getTouches().empty());

    input.handleEvent(makeTouchEvent(haylen::platform::Event::Type::TouchBegan, 2, haylen::math::Vec2{}), viewport);
    input.handleEvent(makeTouchEvent(haylen::platform::Event::Type::TouchCancelled, 2, haylen::math::Vec2{}), viewport);
    EXPECT_EQ(touchOf(input, 2).phase, TouchPhase::Cancelled);
}

// A finger that lands on a touch control belongs to the controls wherever it moves until it lifts, and a finger that lands elsewhere stays the app's.
TEST_F(InputTest, AFingerThatLandsOnATouchControlStaysWithTheControls) {
    Input input;
    const haylen::graphics::Viewport viewport = makeIdentityViewport();
    const std::array<haylen::math::Rect2D, 1> controls{haylen::math::Rect2D{0.0F, 0.0F, 100.0F, 100.0F}};
    input.setControlAreas(controls);

    input.handleEvent(makeTouchEvent(haylen::platform::Event::Type::TouchBegan, 1, haylen::math::Vec2(50.0F, 50.0F)), viewport);
    input.endFrame();
    input.handleEvent(makeTouchEvent(haylen::platform::Event::Type::TouchMoved, 1, haylen::math::Vec2(600.0F, 50.0F)), viewport);
    input.handleEvent(makeTouchEvent(haylen::platform::Event::Type::TouchBegan, 2, haylen::math::Vec2(800.0F, 400.0F)), viewport);
    EXPECT_EQ(input.findTouch(1), nullptr);
    ASSERT_NE(input.findControlTouch(1), nullptr);
    EXPECT_EQ(input.findControlTouch(1)->phase, TouchPhase::Moved);
    EXPECT_EQ(input.findControlTouch(1)->position, haylen::math::Vec2(600.0F, 50.0F));
    ASSERT_EQ(input.getTouches().size(), 1U);
    EXPECT_EQ(input.getTouches()[0].id, 2U);
    EXPECT_TRUE(input.isActive());

    input.handleEvent(makeTouchEvent(haylen::platform::Event::Type::TouchEnded, 1, haylen::math::Vec2(600.0F, 50.0F)), viewport);
    input.endFrame();
    EXPECT_TRUE(input.getControlTouches().empty());
    EXPECT_EQ(input.getTouches().size(), 1U);
}

TEST_F(InputTest, AReusedTouchIdStartsANewTouch) {
    Input input;
    const haylen::graphics::Viewport viewport = makeIdentityViewport();
    input.handleEvent(makeTouchEvent(haylen::platform::Event::Type::TouchBegan, 1, haylen::math::Vec2(10.0F, 10.0F)), viewport);
    input.handleEvent(makeTouchEvent(haylen::platform::Event::Type::TouchEnded, 1, haylen::math::Vec2(10.0F, 10.0F)), viewport);
    input.handleEvent(makeTouchEvent(haylen::platform::Event::Type::TouchBegan, 1, haylen::math::Vec2(50.0F, 50.0F)), viewport);
    input.handleEvent(makeTouchEvent(haylen::platform::Event::Type::TouchMoved, 1, haylen::math::Vec2(60.0F, 50.0F)), viewport);

    ASSERT_EQ(input.getTouches().size(), 2U);
    EXPECT_EQ(input.getTouches()[0].phase, TouchPhase::Ended);
    EXPECT_EQ(input.getTouches()[0].position, haylen::math::Vec2(10.0F, 10.0F));
    EXPECT_EQ(input.getTouches()[1].phase, TouchPhase::Began);
    EXPECT_EQ(input.getTouches()[1].startPosition, haylen::math::Vec2(50.0F, 50.0F));
    EXPECT_EQ(input.getTouches()[1].position, haylen::math::Vec2(60.0F, 50.0F));

    input.endFrame();
    ASSERT_EQ(input.getTouches().size(), 1U);
    EXPECT_EQ(touchOf(input, 1).phase, TouchPhase::Stationary);
}

TEST_F(InputTest, TouchMovesOfOneFrameAddUp) {
    Input input;
    const haylen::graphics::Viewport viewport = makeIdentityViewport();
    input.handleEvent(makeTouchEvent(haylen::platform::Event::Type::TouchBegan, 1, haylen::math::Vec2(10.0F, 10.0F)), viewport);
    input.endFrame();

    input.handleEvent(makeTouchEvent(haylen::platform::Event::Type::TouchMoved, 1, haylen::math::Vec2(20.0F, 10.0F)), viewport);
    input.handleEvent(makeTouchEvent(haylen::platform::Event::Type::TouchMoved, 1, haylen::math::Vec2(35.0F, 15.0F)), viewport);
    const Touch& touch = touchOf(input, 1);
    EXPECT_EQ(touch.position - touch.previousPosition, haylen::math::Vec2(25.0F, 5.0F));
}

TEST_F(InputTest, GamepadEdgesAxesAndDeadzones) {
    Input input;
    std::array<GamepadState, 1> states{makeGamepad(GamepadButton::South, 0.1F)};
    input.updateGamepads(states);
    EXPECT_TRUE(input.isGamepadPressed(0, GamepadButton::South));
    EXPECT_TRUE(input.isGamepadDown(0, GamepadButton::South));
    EXPECT_EQ(input.getGamepadAxis(0, GamepadAxis::LeftX), 0.0F);
    EXPECT_EQ(input.getLastDevice(), InputDevice::Gamepad);
    EXPECT_TRUE(input.getGamepad(0).connected);
    EXPECT_FALSE(input.getGamepad(1).connected);

    states[0] = makeGamepad(GamepadButton::North, 0.6F);
    input.updateGamepads(states);
    EXPECT_TRUE(input.isGamepadReleased(0, GamepadButton::South));
    EXPECT_FALSE(input.isGamepadPressed(0, GamepadButton::South));
    EXPECT_NEAR(input.getGamepadAxis(0, GamepadAxis::LeftX), 0.5F, 1e-5F);
    EXPECT_NEAR(input.getGamepadStick(0, haylen::input::GamepadStick::Left).x, 0.5F, 1e-5F);
    EXPECT_EQ(input.getGamepadStick(0, haylen::input::GamepadStick::Right), haylen::math::Vec2{});

    input.setGamepadDeadZone(0.7F);
    EXPECT_EQ(input.getGamepadDeadZone(), 0.7F);
    EXPECT_EQ(input.getGamepadStick(0, haylen::input::GamepadStick::Left), haylen::math::Vec2{});

    // A negative dead zone would move a resting stick, and one of 1 or more would silence every axis.
    EXPECT_THROW(input.setGamepadDeadZone(-0.1F), std::invalid_argument);
    EXPECT_THROW(input.setGamepadDeadZone(1.0F), std::invalid_argument);
    EXPECT_THROW(input.setGamepadDeadZone(std::numeric_limits<float>::quiet_NaN()), std::invalid_argument);
    EXPECT_EQ(input.getGamepadDeadZone(), 0.7F);

    EXPECT_FALSE(input.getGamepad(7).connected);
    EXPECT_FALSE(input.isGamepadDown(7, GamepadButton::South));
    EXPECT_FALSE(input.isGamepadPressed(7, GamepadButton::South));
    EXPECT_FALSE(input.isGamepadReleased(7, GamepadButton::South));
    EXPECT_EQ(input.getGamepadAxis(7, GamepadAxis::LeftX), 0.0F);
    EXPECT_EQ(input.getGamepadStick(7, haylen::input::GamepadStick::Left), haylen::math::Vec2{});
}

// A slow frame reads a gamepad late, so the count of the presses tells of a tap that is over and of a button that was let go and pressed again.
TEST_F(InputTest, HearsTheGamepadPressesBetweenTwoFrames) {
    constexpr auto kSouth = static_cast<std::size_t>(GamepadButton::South);
    Input input;
    std::array<GamepadState, 1> states{GamepadState{.connected = true}};
    input.updateGamepads(states);

    states[0].presses[kSouth] = 1;
    input.updateGamepads(states);
    EXPECT_TRUE(input.isGamepadPressed(0, GamepadButton::South));
    EXPECT_TRUE(input.isGamepadReleased(0, GamepadButton::South));
    EXPECT_FALSE(input.isGamepadDown(0, GamepadButton::South));
    EXPECT_TRUE(input.isActive());
    EXPECT_EQ(input.getLastDevice(), InputDevice::Gamepad);

    input.updateGamepads(states);
    EXPECT_FALSE(input.isGamepadPressed(0, GamepadButton::South));
    EXPECT_FALSE(input.isGamepadReleased(0, GamepadButton::South));

    states[0].buttons[kSouth] = true;
    states[0].presses[kSouth] = 2;
    input.updateGamepads(states);
    EXPECT_FALSE(input.isGamepadReleased(0, GamepadButton::South));

    states[0].presses[kSouth] = 3;
    input.updateGamepads(states);
    EXPECT_TRUE(input.isGamepadPressed(0, GamepadButton::South));
    EXPECT_TRUE(input.isGamepadReleased(0, GamepadButton::South));
    EXPECT_TRUE(input.isGamepadDown(0, GamepadButton::South));

    // The presses from before the app are not its own, and a hidden button that was pressed again is.
    input.hideHeldButtons();
    EXPECT_FALSE(input.isGamepadPressed(0, GamepadButton::South));
    input.updateGamepads(states);
    EXPECT_FALSE(input.isGamepadPressed(0, GamepadButton::South));
    states[0].presses[kSouth] = 4;
    input.updateGamepads(states);
    EXPECT_TRUE(input.isGamepadPressed(0, GamepadButton::South));
    EXPECT_TRUE(input.isGamepadDown(0, GamepadButton::South));
}

// A button that the engine finds down as it starts, such as one of the hold that left an app that another app launched, reaches the app only once it is pressed again.
TEST_F(InputTest, HiddenButtonsCountOnlyOncePressedAgain) {
    Input input;
    std::array<GamepadState, 1> states{makeGamepad(GamepadButton::Start, 0.0F)};
    states[0].buttons[static_cast<std::size_t>(GamepadButton::Back)] = true;
    input.updateGamepads(states);
    input.hideHeldButtons();
    EXPECT_FALSE(input.isGamepadDown(0, GamepadButton::Start));
    EXPECT_FALSE(input.isGamepadDown(0, GamepadButton::Back));

    states[0].buttons[static_cast<std::size_t>(GamepadButton::South)] = true;
    input.updateGamepads(states);
    EXPECT_FALSE(input.isGamepadPressed(0, GamepadButton::Start));
    EXPECT_TRUE(input.isGamepadPressed(0, GamepadButton::South));

    states[0].buttons[static_cast<std::size_t>(GamepadButton::Start)] = false;
    input.updateGamepads(states);
    EXPECT_FALSE(input.isGamepadReleased(0, GamepadButton::Start));
    EXPECT_FALSE(input.isGamepadDown(0, GamepadButton::Back));

    states[0].buttons[static_cast<std::size_t>(GamepadButton::Start)] = true;
    input.updateGamepads(states);
    EXPECT_TRUE(input.isGamepadPressed(0, GamepadButton::Start));
}

TEST_F(InputTest, LastDeviceFollowsPressesInsteadOfHeldControls) {
    Input input;
    const haylen::graphics::Viewport viewport = makeIdentityViewport();
    std::array<GamepadState, 1> states{makeGamepad(GamepadButton::South)};
    input.updateGamepads(states);
    EXPECT_EQ(input.getLastDevice(), InputDevice::Gamepad);

    // A key pressed while the gamepad button stays down takes over, and so does a touch while a stick stays pushed.
    input.handleEvent(makeKeyEvent(haylen::platform::Event::Type::KeyDown, Key::A), viewport);
    input.updateGamepads(states);
    EXPECT_EQ(input.getLastDevice(), InputDevice::KeyboardMouse);

    states[0].axes[static_cast<std::size_t>(GamepadAxis::LeftX)] = 0.5F;
    input.updateGamepads(states);
    EXPECT_EQ(input.getLastDevice(), InputDevice::Gamepad);

    input.handleEvent(makeKeyEvent(haylen::platform::Event::Type::KeyDown, Key::A, true), viewport);
    EXPECT_EQ(input.getLastDevice(), InputDevice::Gamepad);

    // The on-screen keyboard types for the device in hand.
    haylen::platform::Event onScreen = makeKeyEvent(haylen::platform::Event::Type::KeyDown, Key::Backspace);
    onScreen.typedOnScreen = true;
    input.handleEvent(onScreen, viewport);
    EXPECT_EQ(input.getLastDevice(), InputDevice::Gamepad);

    input.handleEvent(makeTouchEvent(haylen::platform::Event::Type::TouchBegan, 1, haylen::math::Vec2(10.0F, 10.0F)), viewport);
    input.updateGamepads(states);
    EXPECT_EQ(input.getLastDevice(), InputDevice::Touch);
}

TEST(VirtualInputTest, StoresButtonsAndClampedSticks) {
    VirtualInput controls;
    controls.setButton("attack", true);
    controls.setStick("move", haylen::math::Vec2(3.0F, 4.0F));
    EXPECT_TRUE(controls.isButtonDown("attack"));
    EXPECT_FALSE(controls.isButtonDown("jump"));
    EXPECT_NEAR(controls.getStick("move").getLength(), 1.0F, 1e-5F);
    EXPECT_EQ(controls.getStick("look"), haylen::math::Vec2{});
    controls.clear();
    EXPECT_FALSE(controls.isButtonDown("attack"));
}

TEST(BindingTest, ParsesAndPrintsEveryForm) {
    for (const std::string text : {"key:w", "mouse:left", "button:south", "axis:leftY-", "axis:rightTrigger+", "stick:right", "virtual:attack", "virtualStick:move"}) {
        const auto binding = ActionMap::Binding::parse(text);
        ASSERT_TRUE(binding.has_value()) << text;
        EXPECT_EQ(binding->toString(), text);
    }

    for (const std::string text : {"w", "key:hyper", "mouse:extra", "button:x", "axis:leftY", "axis:bad+", "stick:middle", "virtual:", "device:foo"}) {
        EXPECT_FALSE(ActionMap::Binding::parse(text).has_value()) << text;
    }
}

} // namespace haylen::input
