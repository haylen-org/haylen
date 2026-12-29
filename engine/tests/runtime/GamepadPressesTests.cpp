#include <gtest/gtest.h>

#include <cstddef>

#include "runtime/GamepadPresses.hpp"

namespace haylen::platform {

// The keyboard of the system types with the same buttons, so what it hears never reaches the app, neither while it types nor as a press afterwards.
TEST(GamepadPressesTest, KeepsThePressesOfTheKeyboardOfTheSystemFromTheApp) {
    constexpr auto kSouth = static_cast<std::size_t>(input::GamepadButton::South);
    GamepadPresses buttons;
    buttons.setMuted(true);
    buttons.set(input::GamepadButton::South, true);

    input::GamepadState state;
    buttons.copyTo(state);
    EXPECT_FALSE(state.buttons[kSouth]);

    buttons.set(input::GamepadButton::South, false);
    buttons.setMuted(false);
    buttons.copyTo(state);
    EXPECT_EQ(state.presses[kSouth], 0U);

    buttons.set(input::GamepadButton::South, true);
    buttons.copyTo(state);
    EXPECT_TRUE(state.buttons[kSouth]);
    EXPECT_EQ(state.presses[kSouth], 1U);
}

} // namespace haylen::platform
