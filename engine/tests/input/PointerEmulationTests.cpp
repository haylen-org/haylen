#include <gtest/gtest.h>

#include <span>
#include <vector>

#include "haylen/graphics/Viewport.hpp"
#include "haylen/input/Input.hpp"
#include "haylen/input/PointerEmulation.hpp"
#include "haylen/math/Rect.hpp"
#include "haylen/platform/Event.hpp"

namespace haylen::input {

class PointerEmulationTest : public ::testing::Test {
  protected:
    using Type = platform::Event::Type;

    PointerEmulationTest() {
        viewport.update(math::Vec2(1920.0F, 1080.0F), math::Vec2(1920.0F, 1080.0F), graphics::Viewport::ScalingPolicy::Fit);
    }

    [[nodiscard]] std::span<const platform::Event> convert(const platform::Event& event) {
        return emulation.convert(event, input, viewport);
    }

    [[nodiscard]] static platform::Event makeMouse(platform::Event::Type type, MouseButton button = MouseButton::Left) {
        return {.type = type, .mouseButton = button, .position = {40.0F, 50.0F}};
    }

    [[nodiscard]] static platform::Event makeTouch(platform::Event::Type type, std::uint64_t id, math::Vec2 position) {
        platform::Event event{.type = type, .touchCount = 1};
        event.touches[0] = {.id = id, .position = position, .changed = true};
        return event;
    }

    [[nodiscard]] static std::vector<platform::Event::Type> getTypes(std::span<const platform::Event> events) {
        std::vector<platform::Event::Type> types;
        for (const platform::Event& event : events) {
            types.push_back(event.type);
        }

        return types;
    }

    PointerEmulation emulation;
    Input input;
    graphics::Viewport viewport;
};

TEST_F(PointerEmulationTest, LeavesEventsAloneUntilAsked) {
    const platform::Event press = makeMouse(Type::MouseDown);
    const std::span<const platform::Event> events = convert(press);
    ASSERT_EQ(events.size(), 1U);
    EXPECT_EQ(&events[0], &press);
    EXPECT_EQ(convert(makeTouch(Type::TouchBegan, 3, {})).size(), 1U);
}

TEST_F(PointerEmulationTest, TurnsTheLeftMouseButtonIntoAFinger) {
    emulation.setMouseAsTouch(true);
    EXPECT_TRUE(convert(makeMouse(Type::MouseMove)).empty());

    const std::span<const platform::Event> began = convert(makeMouse(Type::MouseDown));
    ASSERT_EQ(getTypes(began), (std::vector{Type::TouchBegan}));
    EXPECT_EQ(began[0].touchCount, 1U);
    EXPECT_EQ(began[0].touches[0].id, PointerEmulation::kMouseTouchId);
    EXPECT_EQ(began[0].touches[0].position, math::Vec2(40.0F, 50.0F));
    EXPECT_EQ(getTypes(convert(makeMouse(Type::MouseMove))), (std::vector{Type::TouchMoved}));
    EXPECT_EQ(getTypes(convert(makeMouse(Type::MouseUp))), (std::vector{Type::TouchEnded}));
    EXPECT_TRUE(convert(makeMouse(Type::MouseMove)).empty());

    // The other buttons and the wheel stay mouse input.
    EXPECT_EQ(getTypes(convert(makeMouse(Type::MouseDown, MouseButton::Right))), (std::vector{Type::MouseDown}));
    EXPECT_EQ(getTypes(convert(makeMouse(Type::MouseScroll))), (std::vector{Type::MouseScroll}));
}

TEST_F(PointerEmulationTest, LetsTheFirstFingerDriveTheMouse) {
    emulation.setTouchAsMouse(true);
    EXPECT_EQ(getTypes(convert(makeTouch(Type::TouchBegan, 1, {10.0F, 20.0F}))), (std::vector{Type::MouseMove, Type::MouseDown, Type::TouchBegan}));

    // A second finger is a touch only, and the first one keeps the mouse until it lifts.
    EXPECT_EQ(getTypes(convert(makeTouch(Type::TouchBegan, 2, {300.0F, 20.0F}))), (std::vector{Type::TouchBegan}));
    EXPECT_EQ(getTypes(convert(makeTouch(Type::TouchMoved, 2, {310.0F, 20.0F}))), (std::vector{Type::TouchMoved}));
    const std::span<const platform::Event> moved = convert(makeTouch(Type::TouchMoved, 1, {15.0F, 25.0F}));
    ASSERT_EQ(getTypes(moved), (std::vector{Type::MouseMove, Type::TouchMoved}));
    EXPECT_EQ(moved[0].position, math::Vec2(15.0F, 25.0F));
    EXPECT_TRUE(moved[0].fromTouch) << "The UI follows the finger and leaves the mouse it drives to the app.";
    EXPECT_FALSE(moved[1].fromTouch);
    EXPECT_EQ(getTypes(convert(makeTouch(Type::TouchCancelled, 1, {15.0F, 25.0F}))), (std::vector{Type::MouseMove, Type::MouseUp, Type::MouseLeave, Type::TouchCancelled}));

    // The next finger down takes the mouse over.
    EXPECT_EQ(getTypes(convert(makeTouch(Type::TouchEnded, 2, {310.0F, 20.0F}))), (std::vector{Type::TouchEnded}));
    EXPECT_EQ(getTypes(convert(makeTouch(Type::TouchBegan, 4, {50.0F, 60.0F}))), (std::vector{Type::MouseMove, Type::MouseDown, Type::TouchBegan}));
}

// A finger that lands on a touch control belongs to the controls, so the mouse follows the next finger of the app instead.
TEST_F(PointerEmulationTest, LeavesAFingerOnATouchControlOutOfTheMouse) {
    emulation.setTouchAsMouse(true);
    const std::vector<math::Rect> controls{{0.0F, 0.0F, 100.0F, 100.0F}};
    input.setControlAreas(controls);
    EXPECT_EQ(getTypes(convert(makeTouch(Type::TouchBegan, 1, {50.0F, 50.0F}))), (std::vector{Type::TouchBegan}));
    EXPECT_EQ(getTypes(convert(makeTouch(Type::TouchMoved, 1, {400.0F, 50.0F}))), (std::vector{Type::TouchMoved}));
    EXPECT_EQ(getTypes(convert(makeTouch(Type::TouchBegan, 2, {300.0F, 20.0F}))), (std::vector{Type::MouseMove, Type::MouseDown, Type::TouchBegan}));
    EXPECT_EQ(getTypes(convert(makeTouch(Type::TouchEnded, 1, {400.0F, 50.0F}))), (std::vector{Type::TouchEnded}));
}

} // namespace haylen::input
