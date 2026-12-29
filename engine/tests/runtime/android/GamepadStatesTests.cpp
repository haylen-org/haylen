#include <gtest/gtest.h>

#include <array>
#include <cstddef>
#include <cstdint>
#include <initializer_list>

#include "haylen/input/Controls.hpp"
#include "haylen/input/GamepadAxis.hpp"
#include "haylen/input/GamepadButton.hpp"
#include "haylen/input/GamepadState.hpp"
#include "haylen/input/Input.hpp"
#include "runtime/android/GamepadStates.hpp"

namespace haylen::platform::android {

class AndroidGamepadStatesTest : public ::testing::Test {
  protected:
    using States = std::array<input::GamepadState, input::Input::kMaxGamepads>;

    static States read(GamepadStates& controllers) {
        States states{};
        controllers.copyTo(states);
        return states;
    }

    static float axis(const input::GamepadState& state, input::GamepadAxis value) {
        return state.axes[static_cast<std::size_t>(value)];
    }

    static bool button(const input::GamepadState& state, input::GamepadButton value) {
        return state.buttons[static_cast<std::size_t>(value)];
    }
};

TEST_F(AndroidGamepadStatesTest, ReleasesTheAxesOfEveryControllerWhenTheWindowLosesTheFocus) {
    GamepadStates controllers;
    controllers.move(7, {.leftX = 0.8F, .rightY = -0.5F, .leftTrigger = 1.0F, .rightTrigger = 0.4F, .hatX = -1.0F});
    controllers.move(9, {.leftY = 0.6F, .hatY = 1.0F});
    controllers.press(7, input::GamepadButton::South, true);
    States states = read(controllers);
    EXPECT_FLOAT_EQ(axis(states[0], input::GamepadAxis::LeftX), 0.8F);
    EXPECT_FLOAT_EQ(axis(states[0], input::GamepadAxis::LeftTrigger), 1.0F);
    EXPECT_TRUE(button(states[0], input::GamepadButton::DpadLeft));
    EXPECT_FLOAT_EQ(axis(states[1], input::GamepadAxis::LeftY), 0.6F);
    EXPECT_TRUE(button(states[1], input::GamepadButton::DpadDown));

    // The sticks, the triggers and the directional pad of the hat come to rest, while the controllers keep their slots and the buttons wait for their releases, which Android still delivers.
    controllers.releaseAxes();
    states = read(controllers);
    for (const std::size_t slot : {0U, 1U}) {
        EXPECT_TRUE(states[slot].connected);
        EXPECT_EQ(states[slot].axes, (std::array<float, input::Controls::kGamepadAxisCount>{}));
        EXPECT_FALSE(button(states[slot], input::GamepadButton::DpadLeft));
        EXPECT_FALSE(button(states[slot], input::GamepadButton::DpadDown));
    }

    EXPECT_TRUE(button(states[0], input::GamepadButton::South));
    EXPECT_FALSE(states[2].connected);

    // The next motion event brings the position of the stick back.
    controllers.move(9, {.leftY = -0.3F});
    EXPECT_FLOAT_EQ(axis(read(controllers)[1], input::GamepadAxis::LeftY), -0.3F);
}

TEST_F(AndroidGamepadStatesTest, ConnectsAControllerThatAndroidAddsBeforeItsFirstEvent) {
    GamepadStates controllers;
    controllers.add(12, {.name = "Wireless Controller", .labels = input::GamepadLabels::Shapes, .vendor = 0x054C, .product = 0x0CE6});
    States states = read(controllers);
    EXPECT_TRUE(states[0].connected);
    EXPECT_EQ(states[0].name, "Wireless Controller");
    EXPECT_EQ(states[0].labels, input::GamepadLabels::Shapes);
    EXPECT_EQ(states[0].vendor, 0x054C);
    EXPECT_EQ(states[0].product, 0x0CE6);
    EXPECT_EQ(controllers.getDevice(0), 12);
    EXPECT_FALSE(controllers.getDevice(1).has_value());

    // Its events keep the slot and the name.
    controllers.press(12, input::GamepadButton::South, true);
    states = read(controllers);
    EXPECT_EQ(states[0].name, "Wireless Controller");
    EXPECT_TRUE(button(states[0], input::GamepadButton::South));
    EXPECT_FALSE(states[1].connected);
}

// A fingerprint reader calls its swipes the buttons of a controller, which must not hide the touch controls of an app or push a controller into the second slot.
TEST_F(AndroidGamepadStatesTest, LeavesTheSlotsToTheControllersWhenAReaderSendsTheirKeys) {
    GamepadStates controllers;
    controllers.press(3, input::GamepadButton::DpadUp, true);
    controllers.refuse(3);
    controllers.press(3, input::GamepadButton::DpadUp, true);
    controllers.pressTrigger(3, true, true);
    controllers.move(3, {.leftX = 1.0F});
    EXPECT_TRUE(controllers.isRefused(3));
    EXPECT_FALSE(read(controllers)[0].connected);

    controllers.add(12, {.name = "Wireless Controller"});
    EXPECT_EQ(controllers.getDevice(0), 12);

    // Android may give the id of a device that it removed to a controller.
    controllers.remove(3);
    controllers.press(3, input::GamepadButton::South, true);
    EXPECT_EQ(controllers.getDevice(1), 3);
}

TEST_F(AndroidGamepadStatesTest, KeepsTheDirectionalPadKeysWhileTheSticksMove) {
    GamepadStates controllers;
    controllers.press(4, input::GamepadButton::DpadUp, true);
    controllers.move(4, {.leftX = 0.3F});
    controllers.releaseAxes();
    EXPECT_TRUE(button(read(controllers)[0], input::GamepadButton::DpadUp));

    // A hat and a key that hold the same direction release it only once both let go.
    controllers.move(4, {.hatY = -1.0F});
    controllers.press(4, input::GamepadButton::DpadUp, false);
    EXPECT_TRUE(button(read(controllers)[0], input::GamepadButton::DpadUp));
    controllers.move(4, {});
    EXPECT_FALSE(button(read(controllers)[0], input::GamepadButton::DpadUp));
}

// A direction that a key of the pad and the hat both report is one press, and a tap between two readings still counts.
TEST_F(AndroidGamepadStatesTest, CountsThePressesOfTheButtonsAndTheDirections) {
    constexpr auto kSouth = static_cast<std::size_t>(input::GamepadButton::South);
    constexpr auto kLeft = static_cast<std::size_t>(input::GamepadButton::DpadLeft);
    GamepadStates controllers;
    controllers.press(7, input::GamepadButton::South, true);
    controllers.press(7, input::GamepadButton::South, false);
    controllers.press(7, input::GamepadButton::DpadLeft, true);
    controllers.move(7, {.hatX = -1.0F});
    controllers.press(7, input::GamepadButton::DpadLeft, false);
    States states = read(controllers);
    EXPECT_FALSE(states[0].buttons[kSouth]);
    EXPECT_EQ(states[0].presses[kSouth], 1U);
    EXPECT_TRUE(states[0].buttons[kLeft]);
    EXPECT_EQ(states[0].presses[kLeft], 1U);

    controllers.move(7, {});
    controllers.move(7, {.hatX = -1.0F});
    EXPECT_EQ(read(controllers)[0].presses[kLeft], 2U);
}

TEST_F(AndroidGamepadStatesTest, KeepsEveryControllerInTheSlotOfItsFirstEvent) {
    GamepadStates controllers;
    controllers.press(4, input::GamepadButton::South, true);
    controllers.move(-1, {.leftX = 0.5F, .hatX = 1.0F, .hatY = -1.0F});

    for (std::size_t slot = 2; slot < input::Input::kMaxGamepads; ++slot) {
        controllers.press(static_cast<std::int32_t>(100 + slot), input::GamepadButton::East, true);
    }

    controllers.press(20, input::GamepadButton::West, true);
    States states = read(controllers);
    EXPECT_TRUE(button(states[0], input::GamepadButton::South));
    EXPECT_FLOAT_EQ(axis(states[1], input::GamepadAxis::LeftX), 0.5F);
    EXPECT_TRUE(button(states[1], input::GamepadButton::DpadRight));
    EXPECT_TRUE(button(states[1], input::GamepadButton::DpadUp));
    EXPECT_TRUE(button(states[2], input::GamepadButton::East));
    EXPECT_TRUE(button(states[input::Input::kMaxGamepads - 1], input::GamepadButton::East));

    for (const input::GamepadState& state : states) {
        EXPECT_TRUE(state.connected);
        EXPECT_EQ(state.name, "Controller");
        EXPECT_FALSE(button(state, input::GamepadButton::West)) << "A controller beyond the last slot waits for a free slot.";
    }

    // A removed controller frees its slot for the next one, and the others stay where they are.
    controllers.remove(-1);
    EXPECT_FALSE(read(controllers)[1].connected);
    controllers.press(20, input::GamepadButton::West, true);
    controllers.press(4, input::GamepadButton::South, false);
    states = read(controllers);
    EXPECT_TRUE(states[1].connected);
    EXPECT_TRUE(button(states[1], input::GamepadButton::West));
    EXPECT_FLOAT_EQ(axis(states[1], input::GamepadAxis::LeftX), 0.0F);
    EXPECT_FALSE(button(states[0], input::GamepadButton::South));
    EXPECT_TRUE(button(states[2], input::GamepadButton::East));
}

// The triggers of a controller without axes for them, such as one of a Nintendo Switch, are keys, which press them all the way, while the keys that a controller with analog triggers sends beside their axes change nothing.
TEST_F(AndroidGamepadStatesTest, PressesTheTriggersThatAreButtonsAllTheWay) {
    GamepadStates controllers;
    controllers.add(7, {.name = "Digital", .analogTriggers = false});
    controllers.add(9, {.name = "Analog"});
    controllers.pressTrigger(7, true, true);
    controllers.pressTrigger(9, true, true);
    controllers.move(7, {.leftX = 0.5F});
    controllers.move(9, {.rightTrigger = 0.4F});
    States states = read(controllers);
    EXPECT_FLOAT_EQ(axis(states[0], input::GamepadAxis::RightTrigger), 1.0F);
    EXPECT_FLOAT_EQ(axis(states[0], input::GamepadAxis::LeftTrigger), 0.0F);
    EXPECT_FLOAT_EQ(axis(states[1], input::GamepadAxis::RightTrigger), 0.4F);

    controllers.pressTrigger(7, true, false);
    states = read(controllers);
    EXPECT_FLOAT_EQ(axis(states[0], input::GamepadAxis::RightTrigger), 0.0F);
}

TEST_F(AndroidGamepadStatesTest, ShowsAPullOfATriggerThatEndedBetweenTwoReadings) {
    GamepadStates controllers;
    controllers.add(7, {.name = "Digital", .analogTriggers = false});
    controllers.add(9, {.name = "Analog"});
    controllers.pressTrigger(7, true, true);
    controllers.pressTrigger(7, true, false);
    controllers.move(9, {.leftTrigger = 0.8F});
    controllers.move(9, {});
    States states = read(controllers);
    EXPECT_FLOAT_EQ(axis(states[0], input::GamepadAxis::RightTrigger), 1.0F);
    EXPECT_FLOAT_EQ(axis(states[1], input::GamepadAxis::LeftTrigger), 0.8F);

    states = read(controllers);
    EXPECT_FLOAT_EQ(axis(states[0], input::GamepadAxis::RightTrigger), 0.0F);
    EXPECT_FLOAT_EQ(axis(states[1], input::GamepadAxis::LeftTrigger), 0.0F);
}

} // namespace haylen::platform::android
