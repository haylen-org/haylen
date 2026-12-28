#include "runtime/android/GamepadStates.hpp"

#include <algorithm>
#include <cstddef>
#include <utility>

#include "haylen/input/GamepadAxis.hpp"

namespace haylen::platform::android {

void GamepadStates::press(std::int32_t device, input::GamepadButton button, bool down) {
    const std::optional<std::size_t> slot = claim(device);
    if (!slot) {
        return;
    }

    const auto direction = std::ranges::find(kDirections, button);
    if (direction == kDirections.end()) {
        buttons[*slot].set(button, down);
        return;
    }

    pads[*slot].set(static_cast<std::size_t>(direction - kDirections.begin()), down);
    holdDirections(*slot);
}

void GamepadStates::move(std::int32_t device, const Motion& motion) {
    if (const std::optional<std::size_t> slot = claim(device)) {
        apply(*slot, motion);
    }
}

void GamepadStates::pressTrigger(std::int32_t device, bool right, bool down) {
    if (const std::optional<std::size_t> slot = claim(device)) {
        triggers[*slot].set(right ? 1 : 0, down);
    }
}

void GamepadStates::releaseAxes() {
    for (std::size_t slot = 0; slot < gamepads.size(); ++slot) {
        apply(slot, {});
    }
}

void GamepadStates::add(std::int32_t device, Controller controller) {
    if (const std::optional<std::size_t> slot = claim(device)) {
        input::GamepadState& state = gamepads[*slot];
        state.name = std::move(controller.name);
        state.labels = controller.labels;
        state.vendor = controller.vendor;
        state.product = controller.product;
        digitalTriggers.set(*slot, !controller.analogTriggers);
    }
}

std::optional<std::int32_t> GamepadStates::getDevice(std::size_t slot) const noexcept {
    return slot < devices.size() ? devices[slot] : std::nullopt;
}

void GamepadStates::remove(std::int32_t device) {
    for (std::size_t index = 0; index < devices.size(); ++index) {
        if (devices[index] == device) {
            devices[index].reset();
            gamepads[index] = {};
            buttons[index] = {};
            pads[index] = {};
            hats[index] = {};
            triggers[index] = {};
            digitalTriggers.reset(index);
        }
    }
}

void GamepadStates::copyTo(std::span<input::GamepadState> states) const {
    for (std::size_t index = 0; index < states.size() && index < gamepads.size(); ++index) {
        states[index] = gamepads[index];
        buttons[index].copyTo(states[index]);
        if (digitalTriggers.test(index)) {
            states[index].axes[static_cast<std::size_t>(input::GamepadAxis::LeftTrigger)] = triggers[index].test(0) ? 1.0F : 0.0F;
            states[index].axes[static_cast<std::size_t>(input::GamepadAxis::RightTrigger)] = triggers[index].test(1) ? 1.0F : 0.0F;
        }
    }
}

// The hat moves the directional pad apart from its keys, so a stick that moves never releases a direction that a key of the pad holds.
void GamepadStates::apply(std::size_t slot, const Motion& motion) {
    input::GamepadState& state = gamepads[slot];
    state.axes[static_cast<std::size_t>(input::GamepadAxis::LeftX)] = motion.leftX;
    state.axes[static_cast<std::size_t>(input::GamepadAxis::LeftY)] = motion.leftY;
    state.axes[static_cast<std::size_t>(input::GamepadAxis::RightX)] = motion.rightX;
    state.axes[static_cast<std::size_t>(input::GamepadAxis::RightY)] = motion.rightY;
    state.axes[static_cast<std::size_t>(input::GamepadAxis::LeftTrigger)] = motion.leftTrigger;
    state.axes[static_cast<std::size_t>(input::GamepadAxis::RightTrigger)] = motion.rightTrigger;
    std::bitset<4>& hat = hats[slot];
    hat.set(0, motion.hatX < -0.5F);
    hat.set(1, motion.hatX > 0.5F);
    hat.set(2, motion.hatY < -0.5F);
    hat.set(3, motion.hatY > 0.5F);
    holdDirections(slot);
}

void GamepadStates::holdDirections(std::size_t slot) {
    for (std::size_t direction = 0; direction < kDirections.size(); ++direction) {
        buttons[slot].set(kDirections[direction], pads[slot].test(direction) || hats[slot].test(direction));
    }
}

std::optional<std::size_t> GamepadStates::claim(std::int32_t device) {
    for (std::size_t index = 0; index < devices.size(); ++index) {
        if (devices[index] == device) {
            return index;
        }
    }

    for (std::size_t index = 0; index < devices.size(); ++index) {
        if (!devices[index]) {
            devices[index] = device;
            gamepads[index] = {.connected = true, .name = "Controller"};
            return index;
        }
    }

    return std::nullopt;
}

} // namespace haylen::platform::android
