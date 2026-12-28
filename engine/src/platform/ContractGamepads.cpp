#include "platform/ContractGamepads.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>

#include "haylen/input/TouchpadFinger.hpp"
#include "haylen/math/Quat.hpp"
#include "haylen/math/Vec3.hpp"

namespace haylen::platform {

GamepadsClient::Pads ContractGamepads::Pads::write(std::span<const input::GamepadState> states) noexcept {
    const std::size_t count = std::min(states.size(), pads.size());
    for (std::size_t index = 0; index < count; ++index) {
        const input::GamepadState& state = states[index];
        Slot& slot = slots[index];
        slot.sensors = ContractGamepads::write(state.motionSensors);
        slot.readings = ContractGamepads::write(state.motion.sensors);

        for (std::size_t finger = 0; finger < slot.fingers.size(); ++finger) {
            const input::TouchpadFinger& touch = state.touchpad[finger];
            slot.fingers[finger] = GamepadsClient::Finger::toC({.down = touch.down, .touchpad = touch.touchpad, .position = touch.position, .pressure = touch.pressure});
        }

        const input::MotionState& motion = state.motion;
        const math::Vec3 acceleration{motion.acceleration[0], motion.acceleration[1], motion.acceleration[2]};
        const math::Vec3 rotationRate{motion.rotationRate[0], motion.rotationRate[1], motion.rotationRate[2]};
        const math::Quat attitude{.x = motion.attitude[0], .y = motion.attitude[1], .z = motion.attitude[2], .w = motion.attitude[3]};
        pads[index] = GamepadsClient::Pad::toC({.connected = state.connected, .name = state.name, .labels = ContractGamepads::write(state.labels), .vendor = state.vendor, .product = state.product, .buttons = state.buttons, .presses = state.presses, .axes = state.axes, .sensors = slot.sensors, .readings = slot.readings, .acceleration = acceleration, .rotationRate = rotationRate, .attitude = attitude, .fingers = slot.fingers});
    }

    return {.slots = std::span<const HaylenPlatformGamepadsPad>(pads.data(), count)};
}

void ContractGamepads::read(const GamepadsClient::Pads& pads, std::span<input::GamepadState> states) {
    for (std::size_t index = 0; index < states.size(); ++index) {
        input::GamepadState& state = states[index];
        if (index >= pads.slots.size()) {
            state = {};
            continue;
        }

        const GamepadsClient::Pad pad = GamepadsClient::Pad::fromC(pads.slots[index]);
        state.connected = pad.connected;
        state.name.assign(pad.name);
        state.labels = read(pad.labels);
        state.vendor = static_cast<std::uint16_t>(pad.vendor);
        state.product = static_cast<std::uint16_t>(pad.product);

        state.buttons.fill(false);
        std::copy_n(pad.buttons.begin(), std::min(pad.buttons.size(), state.buttons.size()), state.buttons.begin());
        state.presses.fill(0);
        std::copy_n(pad.presses.begin(), std::min(pad.presses.size(), state.presses.size()), state.presses.begin());
        state.axes.fill(0.0F);
        std::copy_n(pad.axes.begin(), std::min(pad.axes.size(), state.axes.size()), state.axes.begin());

        state.motionSensors = read(pad.sensors);
        state.motion.sensors = read(pad.readings);
        state.motion.acceleration = {pad.acceleration.x, pad.acceleration.y, pad.acceleration.z};
        state.motion.rotationRate = {pad.rotationRate.x, pad.rotationRate.y, pad.rotationRate.z};
        state.motion.attitude = {pad.attitude.x, pad.attitude.y, pad.attitude.z, pad.attitude.w};

        for (std::size_t finger = 0; finger < state.touchpad.size(); ++finger) {
            if (finger >= pad.fingers.size()) {
                state.touchpad[finger] = {};
                continue;
            }

            const GamepadsClient::Finger touch = GamepadsClient::Finger::fromC(pad.fingers[finger]);
            state.touchpad[finger] = {.down = touch.down, .touchpad = static_cast<std::uint8_t>(touch.touchpad), .position = touch.position, .pressure = touch.pressure};
        }
    }
}

ContractGamepads::Sensors ContractGamepads::write(const input::GamepadMotion::Sensors& value) noexcept {
    Sensors sensors{};
    for (std::size_t index = 0; index < sensors.size(); ++index) {
        sensors[index] = value.test(index);
    }

    return sensors;
}

input::GamepadMotion::Sensors ContractGamepads::read(std::span<const bool> value) noexcept {
    input::GamepadMotion::Sensors sensors;
    const std::size_t count = std::min(value.size(), sensors.size());
    for (std::size_t index = 0; index < count; ++index) {
        sensors.set(index, value[index]);
    }

    return sensors;
}

GamepadsClient::Labels ContractGamepads::write(input::GamepadLabels value) noexcept {
    static_assert(static_cast<GamepadsClient::Labels>(input::GamepadLabels::Unknown) == GamepadsClient::Labels::Unknown && static_cast<GamepadsClient::Labels>(input::GamepadLabels::Letters) == GamepadsClient::Labels::Letters);
    static_assert(static_cast<GamepadsClient::Labels>(input::GamepadLabels::SwappedLetters) == GamepadsClient::Labels::SwappedLetters && static_cast<GamepadsClient::Labels>(input::GamepadLabels::Shapes) == GamepadsClient::Labels::Shapes);
    return static_cast<GamepadsClient::Labels>(value);
}

input::GamepadLabels ContractGamepads::read(GamepadsClient::Labels value) noexcept {
    return static_cast<input::GamepadLabels>(value);
}

} // namespace haylen::platform
