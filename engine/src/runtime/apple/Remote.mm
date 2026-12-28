#import "runtime/apple/Remote.hpp"

#include "haylen/platform/BoundaryGuard.hpp"

namespace haylen::platform::apple {

void Remote::watch(GCMicroGamepad* remote, const std::shared_ptr<GamepadPresses>& buttons) {
    remote.reportsAbsoluteDpadValues = NO;
    buttons->set(input::GamepadButton::South, remote.buttonA.pressed);
    buttons->set(input::GamepadButton::West, remote.buttonX.pressed);
    swipe(*buttons, remote.dpad.xAxis.value, remote.dpad.yAxis.value);

    const std::shared_ptr<GamepadPresses> followed = buttons;
    remote.buttonA.valueChangedHandler = ^(GCControllerButtonInput*, float, BOOL pressed) { BoundaryGuard::run("a button of the remote", [&] { followed->set(input::GamepadButton::South, pressed); }); };
    remote.buttonX.valueChangedHandler = ^(GCControllerButtonInput*, float, BOOL pressed) { BoundaryGuard::run("a button of the remote", [&] { followed->set(input::GamepadButton::West, pressed); }); };
    remote.dpad.valueChangedHandler = ^(GCControllerDirectionPad*, float x, float y) { BoundaryGuard::run("the touch surface of the remote", [&] { swipe(*followed, x, y); }); };
}

void Remote::swipe(GamepadPresses& buttons, float x, float y) {
    buttons.set(input::GamepadButton::DpadLeft, x < -kPressThreshold);
    buttons.set(input::GamepadButton::DpadRight, x > kPressThreshold);
    buttons.set(input::GamepadButton::DpadUp, y > kPressThreshold);
    buttons.set(input::GamepadButton::DpadDown, y < -kPressThreshold);
}

// The engine follows the screen with down as positive.
void Remote::read(GCMicroGamepad* remote, input::GamepadState& state) {
    state.axes[static_cast<std::size_t>(input::GamepadAxis::LeftX)] = remote.dpad.xAxis.value;
    state.axes[static_cast<std::size_t>(input::GamepadAxis::LeftY)] = -remote.dpad.yAxis.value;
}

} // namespace haylen::platform::apple
