#include <gtest/gtest.h>

#include <array>
#include <cstddef>

#include "haylen/graphics/Gizmo.hpp"
#include "haylen/graphics/GizmoMode.hpp"
#include "haylen/graphics/Viewport.hpp"
#include "haylen/input/Input.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/platform/Event.hpp"
#include "input/InputFixture.hpp"

namespace haylen::graphics {

// Feeds the devices of a frame into `input::Input` as the platform does, and reads what `Gizmo::readInput` gathers from them.
class GizmoInputTest : public input::InputFixture {
  protected:
    void press(input::Key key) {
        devices.handleEvent(makeKeyEvent(platform::Event::Type::KeyDown, key), viewport);
    }

    void pad(const input::GamepadState& state) {
        const std::array<input::GamepadState, 1> states{state};
        devices.updateGamepads(states);
    }

    [[nodiscard]] Gizmo::Input read(std::size_t gamepad = 0) const {
        return Gizmo::readInput(devices, {.gamepad = gamepad});
    }

    input::Input devices;
    Viewport viewport = makeIdentityViewport();
};

// The mouse gives its point and whether its left button is down, and a finger takes the place of the mouse while it touches.
TEST_F(GizmoInputTest, ReadsTheMouseAndAFingerInItsPlace) {
    devices.handleEvent(makeMouseEvent(platform::Event::Type::MouseMove, input::MouseButton::Left, {300.0F, 200.0F}), viewport);
    Gizmo::Input input = read();
    ASSERT_TRUE(input.pointer.has_value());
    EXPECT_EQ(*input.pointer, (math::Vec2{300.0F, 200.0F}));
    EXPECT_FALSE(input.down);
    EXPECT_FALSE(input.touch);

    devices.handleEvent(makeMouseEvent(platform::Event::Type::MouseDown, input::MouseButton::Left, {300.0F, 200.0F}), viewport);
    EXPECT_TRUE(read().down);
    devices.handleEvent(makeMouseEvent(platform::Event::Type::MouseUp, input::MouseButton::Left, {300.0F, 200.0F}), viewport);
    devices.handleEvent(makeMouseEvent(platform::Event::Type::MouseDown, input::MouseButton::Right, {300.0F, 200.0F}), viewport);
    EXPECT_FALSE(read().down);

    devices.handleEvent(makeTouchEvent(platform::Event::Type::TouchBegan, 1, {120.0F, 80.0F}), viewport);
    input = read();
    ASSERT_TRUE(input.pointer.has_value());
    EXPECT_EQ(*input.pointer, (math::Vec2{120.0F, 80.0F}));
    EXPECT_TRUE(input.down);
    EXPECT_TRUE(input.touch);
}

// While the UI holds the pointer, the gizmo sees no pointer at all, so a press on a panel over the view never grabs a handle, while the keys still reach it.
TEST_F(GizmoInputTest, LeavesThePointerThatTheInterfaceHolds) {
    devices.handleEvent(makeMouseEvent(platform::Event::Type::MouseDown, input::MouseButton::Left, {300.0F, 200.0F}), viewport);
    devices.handleEvent(makeTouchEvent(platform::Event::Type::TouchBegan, 1, {120.0F, 80.0F}), viewport);
    press(input::Key::E);
    devices.setPointerCaptured(true);

    const Gizmo::Input input = read();
    EXPECT_FALSE(input.pointer.has_value());
    EXPECT_FALSE(input.down);
    EXPECT_FALSE(input.touch);
    EXPECT_EQ(input.mode, GizmoMode::Rotate);
}

// W, E and R ask for the modes, T for the other space and Q for the next handle on the frame they go down, either Control turns the snapping the other way while it is held, and the arrows steer.
TEST_F(GizmoInputTest, ReadsTheKeysOfModesSpaceHandlesSnappingAndSteering) {
    EXPECT_FALSE(read().mode.has_value());
    press(input::Key::W);
    EXPECT_EQ(read().mode, GizmoMode::Move);
    devices.endFrame();
    press(input::Key::R);
    EXPECT_EQ(read().mode, GizmoMode::Scale);
    devices.endFrame();
    EXPECT_FALSE(read().mode.has_value());

    press(input::Key::T);
    press(input::Key::Q);
    press(input::Key::RightControl);
    press(input::Key::Right);
    press(input::Key::Up);
    Gizmo::Input input = read();
    EXPECT_TRUE(input.toggleSpace);
    EXPECT_TRUE(input.nextHandle);
    EXPECT_TRUE(input.snap);
    EXPECT_EQ(input.steer, (math::Vec2{1.0F, -1.0F}));

    devices.endFrame();
    input = read();
    EXPECT_FALSE(input.toggleSpace);
    EXPECT_FALSE(input.nextHandle);
    EXPECT_TRUE(input.snap);
    EXPECT_EQ(input.steer, (math::Vec2{1.0F, -1.0F}));

    press(input::Key::Left);
    EXPECT_EQ(read().steer.x, 0.0F);
}

// The gamepad that the options name steers with its left stick and its pad, held together within -1 and 1, and asks for the next mode with the north button and the next handle with the west button.
TEST_F(GizmoInputTest, ReadsTheGamepadThatItNames) {
    input::GamepadState state = makeGamepad(input::GamepadButton::North, 0.6F);
    state.buttons[static_cast<std::size_t>(input::GamepadButton::DpadRight)] = true;
    state.buttons[static_cast<std::size_t>(input::GamepadButton::DpadDown)] = true;
    pad(state);

    Gizmo::Input input = read();
    EXPECT_TRUE(input.nextMode);
    EXPECT_FALSE(input.nextHandle);
    EXPECT_EQ(input.steer, (math::Vec2{1.0F, 1.0F}));
    EXPECT_FALSE(read(1).nextMode);
    EXPECT_EQ(read(1).steer, (math::Vec2{}));

    devices.endFrame();
    pad(makeGamepad(input::GamepadButton::West, -0.6F));
    input = read();
    EXPECT_FALSE(input.nextMode);
    EXPECT_TRUE(input.nextHandle);
    EXPECT_LT(input.steer.x, -0.3F);
    EXPECT_GE(input.steer.x, -1.0F);
}

} // namespace haylen::graphics
