#include "runtime/sdl/Gamepads.hpp"

#include <algorithm>
#include <cmath>
#include <limits>

#include "runtime/GamepadVendors.hpp"

namespace haylen::platform::sdl {

Gamepads::~Gamepads() {
    for (const Controller& controller : opened) {
        SDL_CloseGamepad(controller.pad);
    }
}

void Gamepads::handle(const SDL_Event& event) {
    switch (event.type) {
    case SDL_EVENT_GAMEPAD_ADDED:
        open(event.gdevice.which);
        break;
    case SDL_EVENT_GAMEPAD_REMOVED:
        close(event.gdevice.which);
        break;
    case SDL_EVENT_GAMEPAD_BUTTON_DOWN:
    case SDL_EVENT_GAMEPAD_BUTTON_UP:
        press(event.gbutton);
        break;
    case SDL_EVENT_GAMEPAD_AXIS_MOTION:
        pull(event.gaxis);
        break;
    default:
        break;
    }
}

// The buttons that are already down and the triggers that are already pulled as the controller opens send no event, so they are read once.
void Gamepads::open(SDL_JoystickID id) {
    SDL_Gamepad* pad = SDL_OpenGamepad(id);
    if (pad == nullptr) {
        return;
    }

    Controller& controller = opened.emplace_back(Controller{.pad = pad, .buttons = {}, .triggers = {}});
    for (const auto& [source, button] : kButtons) {
        controller.buttons.set(button, SDL_GetGamepadButton(pad, source));
    }

    for (const auto& [source, side] : kTriggers) {
        controller.triggers.set(side, readTrigger(SDL_GetGamepadAxis(pad, source)));
    }

    applyMotion(pad);
}

void Gamepads::close(SDL_JoystickID id) {
    SDL_Gamepad* pad = SDL_GetGamepadFromID(id);
    const auto found = std::ranges::find(opened, pad, &Controller::pad);
    if (pad == nullptr || found == opened.end()) {
        return;
    }

    opened.erase(found);
    SDL_CloseGamepad(pad);
}

void Gamepads::press(const SDL_GamepadButtonEvent& event) {
    const auto button = std::ranges::find(kButtons, static_cast<SDL_GamepadButton>(event.button), &decltype(kButtons)::value_type::first);
    const auto controller = std::ranges::find(opened, SDL_GetGamepadFromID(event.which), &Controller::pad);
    if (button != kButtons.end() && controller != opened.end()) {
        controller->buttons.set(button->second, event.down);
    }
}

void Gamepads::pull(const SDL_GamepadAxisEvent& event) {
    const auto trigger = std::ranges::find(kTriggers, static_cast<SDL_GamepadAxis>(event.axis), &decltype(kTriggers)::value_type::first);
    const auto controller = std::ranges::find(opened, SDL_GetGamepadFromID(event.which), &Controller::pad);
    if (trigger != kTriggers.end() && controller != opened.end()) {
        controller->triggers.set(trigger->second, readTrigger(event.value));
    }
}

void Gamepads::poll(std::span<input::GamepadState> states) {
    connected.clear();
    for (const Controller& controller : opened) {
        connected.push_back(controller.pad);
    }

    slots.update(connected);

    for (std::size_t index = 0; index < states.size(); ++index) {
        const auto controller = std::ranges::find(opened, slots.getController(index), &Controller::pad);
        if (controller == opened.end()) {
            states[index] = {};
            continue;
        }

        read(*controller, states[index]);
    }
}

void Gamepads::rumble(std::size_t slot, float low, float high, float seconds) const {
    const Controller* controller = find(slots.getController(slot));
    if (controller == nullptr) {
        return;
    }

    const auto strength = [](float value) { return static_cast<Uint16>(std::lround(std::clamp(value, 0.0F, 1.0F) * 65535.0F)); };
    const double milliseconds = std::min(std::round(static_cast<double>(seconds) * 1000.0), static_cast<double>(std::numeric_limits<Uint32>::max()));
    SDL_RumbleGamepad(controller->pad, strength(low), strength(high), static_cast<Uint32>(std::max(milliseconds, 0.0)));
}

void Gamepads::setMotion(input::GamepadMotion::Sensors sensors) {
    motion = sensors;

    for (const Controller& controller : opened) {
        applyMotion(controller.pad);
    }
}

void Gamepads::applyMotion(SDL_Gamepad* pad) const {
    for (const auto& [sensor, type] : kSensors) {
        if (SDL_GamepadHasSensor(pad, type)) {
            SDL_SetGamepadSensorEnabled(pad, type, motion.test(static_cast<std::size_t>(sensor)));
        }
    }
}

input::GamepadLabels Gamepads::getLabels(SDL_GamepadButtonLabel south) noexcept {
    switch (south) {
    case SDL_GAMEPAD_BUTTON_LABEL_A:
        return input::GamepadLabels::Letters;
    case SDL_GAMEPAD_BUTTON_LABEL_B:
        return input::GamepadLabels::SwappedLetters;
    case SDL_GAMEPAD_BUTTON_LABEL_CROSS:
        return input::GamepadLabels::Shapes;
    default:
        return input::GamepadLabels::Unknown;
    }
}

float Gamepads::readStick(Sint16 value) noexcept {
    return value < 0 ? static_cast<float>(value) / 32768.0F : static_cast<float>(value) / 32767.0F;
}

float Gamepads::readTrigger(Sint16 value) noexcept {
    return std::clamp(static_cast<float>(value) / 32767.0F, 0.0F, 1.0F);
}

const Gamepads::Controller* Gamepads::find(const void* identity) const noexcept {
    const auto found = std::ranges::find_if(opened, [identity](const Controller& controller) { return controller.pad == identity; });
    return found != opened.end() ? &*found : nullptr;
}

void Gamepads::read(Controller& controller, input::GamepadState& state) const {
    SDL_Gamepad* pad = controller.pad;
    const char* name = SDL_GetGamepadName(pad);
    state.connected = true;
    state.name = name != nullptr ? name : "Controller";
    state.vendor = SDL_GetGamepadVendor(pad);
    state.product = SDL_GetGamepadProduct(pad);
    state.labels = byVendor ? GamepadVendors::getLabels(state.vendor) : getLabels(SDL_GetGamepadButtonLabel(pad, SDL_GAMEPAD_BUTTON_SOUTH));
    controller.buttons.copyTo(state);
    state.axes[static_cast<std::size_t>(input::GamepadAxis::LeftX)] = readStick(SDL_GetGamepadAxis(pad, SDL_GAMEPAD_AXIS_LEFTX));
    state.axes[static_cast<std::size_t>(input::GamepadAxis::LeftY)] = readStick(SDL_GetGamepadAxis(pad, SDL_GAMEPAD_AXIS_LEFTY));
    state.axes[static_cast<std::size_t>(input::GamepadAxis::RightX)] = readStick(SDL_GetGamepadAxis(pad, SDL_GAMEPAD_AXIS_RIGHTX));
    state.axes[static_cast<std::size_t>(input::GamepadAxis::RightY)] = readStick(SDL_GetGamepadAxis(pad, SDL_GAMEPAD_AXIS_RIGHTY));
    controller.triggers.take(state);
    readMotion(pad, state);
    readTouchpads(pad, state);
}

// SDL reports the sensors of a controller with y out of its face and z toward the person, in meters per second squared and radians per second.
void Gamepads::readMotion(SDL_Gamepad* pad, input::GamepadState& state) {
    state.motionSensors.reset();
    state.motion = {};
    for (const auto& [sensor, type] : kSensors) {
        const auto slot = static_cast<std::size_t>(sensor);

        if (!SDL_GamepadHasSensor(pad, type)) {
            continue;
        }

        state.motionSensors.set(slot);
        std::array<float, 3> values{};
        if (!SDL_GamepadSensorEnabled(pad, type) || !SDL_GetGamepadSensorData(pad, type, values.data(), static_cast<int>(values.size()))) {
            continue;
        }

        state.motion.sensors.set(slot);
        (sensor == input::MotionSensor::Accelerometer ? state.motion.acceleration : state.motion.rotationRate) = toFlatAxes(values);
    }
}

std::array<float, 3> Gamepads::toFlatAxes(const std::array<float, 3>& value) noexcept {
    return {value[0], -value[2], value[1]};
}

// The fingers of every touchpad of the controller fill the slots in order, as many as fit.
void Gamepads::readTouchpads(SDL_Gamepad* pad, input::GamepadState& state) {
    state.touchpad = {};
    std::size_t slot = 0;
    const int touchpads = SDL_GetNumGamepadTouchpads(pad);
    for (int touchpad = 0; touchpad < touchpads && slot < state.touchpad.size(); ++touchpad) {
        const int fingers = SDL_GetNumGamepadTouchpadFingers(pad, touchpad);
        for (int finger = 0; finger < fingers && slot < state.touchpad.size(); ++finger) {
            input::TouchpadFinger& reading = state.touchpad[slot++];
            reading.touchpad = static_cast<std::uint8_t>(touchpad);
            SDL_GetGamepadTouchpadFinger(pad, touchpad, finger, &reading.down, &reading.position.x, &reading.position.y, &reading.pressure);
        }
    }
}

} // namespace haylen::platform::sdl
