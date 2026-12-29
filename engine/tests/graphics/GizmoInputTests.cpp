#include <gtest/gtest.h>

#include <array>
#include <cstddef>

#include "haylen/graphics/Gizmo.hpp"
#include "haylen/graphics/GizmoMode.hpp"
#include "haylen/graphics/GizmoView.hpp"
#include "haylen/graphics/Viewport.hpp"
#include "haylen/input/Input.hpp"
#include "haylen/math/Transform2D.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/platform/Event.hpp"
#include "haylen/viewport/ScalingPolicy.hpp"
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
    Gizmo::Input gathered = read();
    ASSERT_TRUE(gathered.pointer.has_value());
    EXPECT_EQ(*gathered.pointer, (math::Vec2{300.0F, 200.0F}));
    EXPECT_FALSE(gathered.down);
    EXPECT_FALSE(gathered.touch);

    devices.handleEvent(makeMouseEvent(platform::Event::Type::MouseDown, input::MouseButton::Left, {300.0F, 200.0F}), viewport);
    EXPECT_TRUE(read().down);
    devices.handleEvent(makeMouseEvent(platform::Event::Type::MouseUp, input::MouseButton::Left, {300.0F, 200.0F}), viewport);
    devices.handleEvent(makeMouseEvent(platform::Event::Type::MouseDown, input::MouseButton::Right, {300.0F, 200.0F}), viewport);
    EXPECT_FALSE(read().down);

    // A press that began and ended since the frame before tells where it went down and where it let go.
    devices.endFrame();
    devices.handleEvent(makeMouseEvent(platform::Event::Type::MouseDown, input::MouseButton::Left, {100.0F, 200.0F}), viewport);
    devices.handleEvent(makeMouseEvent(platform::Event::Type::MouseUp, input::MouseButton::Left, {180.0F, 200.0F}), viewport);
    gathered = read();
    EXPECT_FALSE(gathered.down);
    EXPECT_EQ(gathered.start, (math::Vec2{100.0F, 200.0F}));
    EXPECT_EQ(gathered.pointer, (math::Vec2{180.0F, 200.0F}));
    devices.endFrame();
    EXPECT_FALSE(read().start.has_value());

    devices.handleEvent(makeTouchEvent(platform::Event::Type::TouchBegan, 1, {120.0F, 80.0F}), viewport);
    gathered = read();
    ASSERT_TRUE(gathered.pointer.has_value());
    EXPECT_EQ(*gathered.pointer, (math::Vec2{120.0F, 80.0F}));
    EXPECT_TRUE(gathered.down);
    EXPECT_TRUE(gathered.touch);
}

// A window that changes under a held handle, one that turns and one that goes to full screen in the same shape, leaves the target where it is until the mouse or the finger reports its place in it, and the drag goes on from there.
TEST_F(GizmoInputTest, WaitsForThePointerToReportItsPlaceInAWindowThatChanged) {
    constexpr math::Vec2 kDesign{1280.0F, 720.0F};
    constexpr float kFrame = 1.0F / 60.0F;
    for (const math::Vec2 size : {math::Vec2{720.0F, 1280.0F}, math::Vec2{1920.0F, 1080.0F}}) {
        for (const bool touch : {false, true}) {
            SCOPED_TRACE(testing::Message() << size.x << " by " << size.y << (touch ? ", a finger" : ", the mouse"));
            input::Input held;
            Viewport shown;
            shown.update(kDesign, kDesign, viewport::ScalingPolicy::Fit);
            Gizmo gizmo({});
            // clang-format off
            const auto point = [&](platform::Event::Type mouse, platform::Event::Type finger, math::Vec2 place) {
                held.endFrame();
                held.handleEvent(touch ? makeTouchEvent(finger, 1, place) : makeMouseEvent(mouse, input::MouseButton::Left, place), shown);
            };
            const auto follow = [&] {
                return gizmo.update(GizmoView::flat(math::Transform2D::translation({400.0F, 360.0F}), shown.getVisibleRect()), Gizmo::readInput(held, {}), kFrame);
            };
            // clang-format on

            point(platform::Event::Type::MouseDown, platform::Event::Type::TouchBegan, {460.0F, 360.0F});
            follow();
            ASSERT_TRUE(gizmo.isDragging());
            point(platform::Event::Type::MouseMove, platform::Event::Type::TouchMoved, {500.0F, 360.0F});
            EXPECT_TRUE(follow());
            EXPECT_NEAR(gizmo.getTransform().position.x, 40.0F, 0.1F);

            const Viewport before = shown;
            shown.update(size, kDesign, viewport::ScalingPolicy::Fit);
            held.followViewport(before, shown);
            EXPECT_FALSE(follow());
            EXPECT_NEAR(gizmo.getTransform().position.x, 40.0F, 0.1F);

            const math::Vec2 place = shown.toFramebuffer({700.0F, 300.0F});
            point(platform::Event::Type::MouseMove, platform::Event::Type::TouchMoved, place);
            EXPECT_FALSE(follow());
            EXPECT_NEAR(gizmo.getTransform().position.x, 40.0F, 0.1F);

            point(platform::Event::Type::MouseMove, platform::Event::Type::TouchMoved, shown.toFramebuffer({730.0F, 300.0F}));
            EXPECT_TRUE(follow());
            EXPECT_NEAR(gizmo.getTransform().position.x, 70.0F, 0.1F);
        }
    }
}

// While the UI holds the pointer, the gizmo sees no pointer at all, so a press on a panel over the view never grabs a handle, while the keys still reach it.
TEST_F(GizmoInputTest, LeavesThePointerThatTheInterfaceHolds) {
    devices.handleEvent(makeMouseEvent(platform::Event::Type::MouseDown, input::MouseButton::Left, {300.0F, 200.0F}), viewport);
    devices.handleEvent(makeTouchEvent(platform::Event::Type::TouchBegan, 1, {120.0F, 80.0F}), viewport);
    press(input::Key::E);
    devices.setPointerCaptured(true);

    const Gizmo::Input gathered = read();
    EXPECT_FALSE(gathered.pointer.has_value());
    EXPECT_FALSE(gathered.down);
    EXPECT_FALSE(gathered.touch);
    EXPECT_EQ(gathered.mode, GizmoMode::Rotate);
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
    Gizmo::Input gathered = read();
    EXPECT_TRUE(gathered.toggleSpace);
    EXPECT_TRUE(gathered.nextHandle);
    EXPECT_TRUE(gathered.snap);
    EXPECT_EQ(gathered.steer, (math::Vec2{1.0F, -1.0F}));

    devices.endFrame();
    gathered = read();
    EXPECT_FALSE(gathered.toggleSpace);
    EXPECT_FALSE(gathered.nextHandle);
    EXPECT_TRUE(gathered.snap);
    EXPECT_EQ(gathered.steer, (math::Vec2{1.0F, -1.0F}));

    press(input::Key::Left);
    EXPECT_EQ(read().steer.x, 0.0F);
}

// The gamepad that the options name steers with its left stick and its pad, held together within -1 and 1, and asks for the next mode with the north button and the next handle with the west button.
TEST_F(GizmoInputTest, ReadsTheGamepadThatItNames) {
    input::GamepadState state = makeGamepad(input::GamepadButton::North, 0.6F);
    state.buttons[static_cast<std::size_t>(input::GamepadButton::DpadRight)] = true;
    state.buttons[static_cast<std::size_t>(input::GamepadButton::DpadDown)] = true;
    pad(state);

    Gizmo::Input gathered = read();
    EXPECT_TRUE(gathered.nextMode);
    EXPECT_FALSE(gathered.nextHandle);
    EXPECT_EQ(gathered.steer, (math::Vec2{1.0F, 1.0F}));
    EXPECT_FALSE(read(1).nextMode);
    EXPECT_EQ(read(1).steer, (math::Vec2{}));

    devices.endFrame();
    pad(makeGamepad(input::GamepadButton::West, -0.6F));
    gathered = read();
    EXPECT_FALSE(gathered.nextMode);
    EXPECT_TRUE(gathered.nextHandle);
    EXPECT_LT(gathered.steer.x, -0.3F);
    EXPECT_GE(gathered.steer.x, -1.0F);
}

} // namespace haylen::graphics
