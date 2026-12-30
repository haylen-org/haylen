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
    const std::optional<std::size_t> slot = claim(device);
    if (slot && digitalTriggers.test(*slot)) {
        triggers[*slot].set(right ? GamepadTriggers::Side::Right : GamepadTriggers::Side::Left, down ? 1.0F : 0.0F);
    }
}

void GamepadStates::releaseAxes() {
    for (std::size_t slot = 0; slot < gamepads.size(); ++slot) {
        if (mapped[slot]) {
            const std::vector<float> rest(mapped[slot]->axes.size(), 0.0F);
            moveMapped(*devices[slot], rest, 0.0F, 0.0F);
        } else {
            apply(slot, {});
        }
    }
}

const std::vector<GamepadMappings::Axis>* GamepadStates::findMappedAxes(std::int32_t device) const noexcept {
    const auto found = std::ranges::find(devices, std::optional<std::int32_t>(device));
    const std::size_t slot = static_cast<std::size_t>(found - devices.begin());
    return found != devices.end() && mapped[slot] ? &mapped[slot]->axes : nullptr;
}

void GamepadStates::pressMapped(std::int32_t device, std::size_t key, bool down) {
    const std::optional<std::size_t> slot = claim(device);
    if (slot && mapped[*slot]) {
        mapped[*slot]->report.buttons.set(key, down);
        applyMapped(*slot);
    }
}

void GamepadStates::moveMapped(std::int32_t device, std::span<const float> values, float hatX, float hatY) {
    const std::optional<std::size_t> slot = claim(device);
    if (!slot || !mapped[*slot]) {
        return;
    }

    Mapped& controller = *mapped[*slot];
    for (std::size_t index = 0; index < controller.axes.size() && index < values.size(); ++index) {
        controller.report.axes[index] = controller.axes[index].measure(values[index]);
    }
    controller.hat = readHat(hatX, hatY);
    applyMapped(*slot);
}

// The hat counts as the keys of the directional pad, as the list of the mappings has it.
void GamepadStates::applyMapped(std::size_t slot) {
    static constexpr std::array<std::size_t, 4> kHatKeys{GamepadMapping::kDpadLeft, GamepadMapping::kDpadRight, GamepadMapping::kDpadUp, GamepadMapping::kDpadDown};
    const Mapped& controller = *mapped[slot];
    GamepadMapping::Report report = controller.report;
    for (std::size_t direction = 0; direction < kHatKeys.size(); ++direction) {
        if (controller.hat.test(direction)) {
            report.buttons.set(kHatKeys[direction]);
        }
    }

    const GamepadMapping::State found = controller.mapping.apply(report);
    for (std::size_t button = 0; button < found.buttons.size(); ++button) {
        buttons[slot].set(static_cast<input::GamepadButton>(button), found.buttons.test(button));
    }
    for (const input::GamepadAxis axis : {input::GamepadAxis::LeftX, input::GamepadAxis::LeftY, input::GamepadAxis::RightX, input::GamepadAxis::RightY}) {
        gamepads[slot].axes[static_cast<std::size_t>(axis)] = found.axes[static_cast<std::size_t>(axis)];
    }
    triggers[slot].set(GamepadTriggers::Side::Left, found.axes[static_cast<std::size_t>(input::GamepadAxis::LeftTrigger)]);
    triggers[slot].set(GamepadTriggers::Side::Right, found.axes[static_cast<std::size_t>(input::GamepadAxis::RightTrigger)]);
}

std::bitset<4> GamepadStates::readHat(float x, float y) noexcept {
    std::bitset<4> hat;
    hat.set(0, x < -0.5F);
    hat.set(1, x > 0.5F);
    hat.set(2, y < -0.5F);
    hat.set(3, y > 0.5F);
    return hat;
}

void GamepadStates::add(std::int32_t device, Controller controller) {
    std::erase(refused, device);
    if (const std::optional<std::size_t> slot = claim(device)) {
        input::GamepadState& state = gamepads[*slot];
        state.name = std::move(controller.name);
        state.labels = controller.labels;
        state.vendor = controller.vendor;
        state.product = controller.product;
        digitalTriggers.set(*slot, !controller.analogTriggers);
        mapped[*slot].reset();
        if (controller.mapping) {
            GamepadMapping::Report report;
            for (const GamepadMappings::Axis& axis : controller.axes) {
                report.axes.push_back(axis.measure(0.0F));
            }
            mapped[*slot] = {.mapping = std::move(*controller.mapping), .axes = std::move(controller.axes), .report = std::move(report), .hat = {}};
        }
    }
}

std::optional<std::int32_t> GamepadStates::getDevice(std::size_t slot) const noexcept {
    return slot < devices.size() ? devices[slot] : std::nullopt;
}

void GamepadStates::refuse(std::int32_t device) {
    remove(device);
    refused.push_back(device);
}

bool GamepadStates::isRefused(std::int32_t device) const noexcept {
    return std::ranges::find(refused, device) != refused.end();
}

void GamepadStates::remove(std::int32_t device) {
    std::erase(refused, device);
    for (std::size_t index = 0; index < devices.size(); ++index) {
        if (devices[index] == device) {
            devices[index].reset();
            gamepads[index] = {};
            buttons[index] = {};
            pads[index] = {};
            hats[index] = {};
            triggers[index] = {};
            digitalTriggers.reset(index);
            mapped[index].reset();
        }
    }
}

void GamepadStates::copyTo(std::span<input::GamepadState> states) {
    for (std::size_t index = 0; index < states.size() && index < gamepads.size(); ++index) {
        states[index] = gamepads[index];
        buttons[index].copyTo(states[index]);
        triggers[index].take(states[index]);
    }
}

// The hat moves the directional pad apart from its keys, so a stick that moves never releases a direction that a key of the pad holds.
void GamepadStates::apply(std::size_t slot, const Motion& motion) {
    input::GamepadState& state = gamepads[slot];
    state.axes[static_cast<std::size_t>(input::GamepadAxis::LeftX)] = motion.leftX;
    state.axes[static_cast<std::size_t>(input::GamepadAxis::LeftY)] = motion.leftY;
    state.axes[static_cast<std::size_t>(input::GamepadAxis::RightX)] = motion.rightX;
    state.axes[static_cast<std::size_t>(input::GamepadAxis::RightY)] = motion.rightY;
    if (!digitalTriggers.test(slot)) {
        triggers[slot].set(GamepadTriggers::Side::Left, motion.leftTrigger);
        triggers[slot].set(GamepadTriggers::Side::Right, motion.rightTrigger);
    }

    hats[slot] = readHat(motion.hatX, motion.hatY);
    holdDirections(slot);
}

void GamepadStates::holdDirections(std::size_t slot) {
    for (std::size_t direction = 0; direction < kDirections.size(); ++direction) {
        buttons[slot].set(kDirections[direction], pads[slot].test(direction) || hats[slot].test(direction));
    }
}

std::optional<std::size_t> GamepadStates::claim(std::int32_t device) {
    if (isRefused(device)) {
        return std::nullopt;
    }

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
