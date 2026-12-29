#include "runtime/android/Gamepads.hpp"

#include <android/input.h>

#include <algorithm>
#include <cmath>
#include <initializer_list>
#include <limits>
#include <optional>
#include <utility>

#include "runtime/GamepadVendors.hpp"

namespace haylen::platform::android {

Gamepads::Gamepads(std::shared_ptr<Jni> value) : jni(std::move(value)) {
    const jclass gamepads = jni->findClass("dev/haylen/HaylenGamepads");
    rumbleMethod = jni->findMethod(gamepads, "rumble", "(IFFJ)V");
}

void Gamepads::enableAxes() {
    for (const std::int32_t axis : {AMOTION_EVENT_AXIS_Z, AMOTION_EVENT_AXIS_RZ, AMOTION_EVENT_AXIS_LTRIGGER, AMOTION_EVENT_AXIS_RTRIGGER, AMOTION_EVENT_AXIS_BRAKE, AMOTION_EVENT_AXIS_GAS, AMOTION_EVENT_AXIS_HAT_X, AMOTION_EVENT_AXIS_HAT_Y}) {
        GameActivityPointerAxes_enableAxis(axis);
    }
}

bool Gamepads::takesKey(const GameActivityKeyEvent& event) {
    input::GamepadButton button{};
    return isController(event.deviceId, event.source) && (isTrigger(event.keyCode) || toButton(event.keyCode, button));
}

bool Gamepads::handleMotion(const GameActivityMotionEvent& event) {
    if (!isController(event.deviceId, event.source)) {
        return false;
    }

    readMotion(event);
    return true;
}

void Gamepads::poll(std::span<input::GamepadState> states) {
    const std::scoped_lock lock(mutex);
    controllers.copyTo(states);
}

void Gamepads::add(std::int32_t device, std::string name, std::uint16_t vendor, std::uint16_t product, bool analogTriggers) {
    const std::scoped_lock lock(mutex);
    controllers.add(device, {.name = std::move(name), .labels = GamepadVendors::getLabels(vendor), .vendor = vendor, .product = product, .analogTriggers = analogTriggers});
}

void Gamepads::rumble(std::size_t slot, const Rumble& rumble) {
    std::optional<std::int32_t> device;
    {
        const std::scoped_lock lock(mutex);
        device = controllers.getDevice(slot);
    }

    if (device) {
        const auto milliseconds = static_cast<jlong>(std::llround(std::min(static_cast<double>(rumble.duration) * 1000.0, static_cast<double>(std::numeric_limits<jint>::max()))));
        jni->call(rumbleMethod, {{.i = *device}, {.f = rumble.low}, {.f = rumble.high}, {.j = milliseconds}});
    }
}

void Gamepads::remove(std::int32_t device) {
    const std::scoped_lock lock(mutex);
    controllers.remove(device);
}

void Gamepads::refuse(std::int32_t device) {
    const std::scoped_lock lock(mutex);
    controllers.refuse(device);
}

void Gamepads::releaseAxes() {
    const std::scoped_lock lock(mutex);
    controllers.releaseAxes();
}

bool Gamepads::isController(std::int32_t device, std::int32_t source) {
    const auto origin = static_cast<std::uint32_t>(source);
    if ((origin & AINPUT_SOURCE_GAMEPAD) != AINPUT_SOURCE_GAMEPAD && (origin & AINPUT_SOURCE_JOYSTICK) != AINPUT_SOURCE_JOYSTICK) {
        return false;
    }

    const std::scoped_lock lock(mutex);
    return !controllers.isRefused(device);
}

bool Gamepads::handleKey(const GameActivityKeyEvent& event) {
    if (!takesKey(event)) {
        return false;
    }

    const bool down = event.action != AKEY_EVENT_ACTION_UP;
    const std::scoped_lock lock(mutex);
    if (isTrigger(event.keyCode)) {
        controllers.pressTrigger(event.deviceId, event.keyCode == AKEYCODE_BUTTON_R2, down);
        return true;
    }

    input::GamepadButton button{};
    static_cast<void>(toButton(event.keyCode, button));
    controllers.press(event.deviceId, button, down);
    return true;
}

bool Gamepads::isTrigger(std::int32_t code) noexcept {
    return code == AKEYCODE_BUTTON_L2 || code == AKEYCODE_BUTTON_R2;
}

void Gamepads::readMotion(const GameActivityMotionEvent& event) {
    const GameActivityPointerAxes& axes = event.pointers[0];
    const auto value = [&axes](std::int32_t axis) { return GameActivityPointerAxes_getAxisValue(&axes, axis); };
    const GamepadStates::Motion motion{
        .leftX = value(AMOTION_EVENT_AXIS_X),
        .leftY = value(AMOTION_EVENT_AXIS_Y),
        .rightX = value(AMOTION_EVENT_AXIS_Z),
        .rightY = value(AMOTION_EVENT_AXIS_RZ),
        .leftTrigger = std::max(value(AMOTION_EVENT_AXIS_LTRIGGER), value(AMOTION_EVENT_AXIS_BRAKE)),
        .rightTrigger = std::max(value(AMOTION_EVENT_AXIS_RTRIGGER), value(AMOTION_EVENT_AXIS_GAS)),
        .hatX = value(AMOTION_EVENT_AXIS_HAT_X),
        .hatY = value(AMOTION_EVENT_AXIS_HAT_Y),
    };
    const std::scoped_lock lock(mutex);
    controllers.move(event.deviceId, motion);
}

bool Gamepads::toButton(std::int32_t code, input::GamepadButton& button) {
    switch (code) {
    case AKEYCODE_BUTTON_A:
        button = input::GamepadButton::South;
        return true;
    case AKEYCODE_BUTTON_B:
        button = input::GamepadButton::East;
        return true;
    case AKEYCODE_BUTTON_X:
        button = input::GamepadButton::West;
        return true;
    case AKEYCODE_BUTTON_Y:
        button = input::GamepadButton::North;
        return true;
    case AKEYCODE_BUTTON_L1:
        button = input::GamepadButton::LeftShoulder;
        return true;
    case AKEYCODE_BUTTON_R1:
        button = input::GamepadButton::RightShoulder;
        return true;
    case AKEYCODE_BUTTON_SELECT:
        button = input::GamepadButton::Back;
        return true;
    case AKEYCODE_BUTTON_START:
        button = input::GamepadButton::Start;
        return true;
    case AKEYCODE_BUTTON_MODE:
        button = input::GamepadButton::Guide;
        return true;
    case AKEYCODE_BUTTON_THUMBL:
        button = input::GamepadButton::LeftStick;
        return true;
    case AKEYCODE_BUTTON_THUMBR:
        button = input::GamepadButton::RightStick;
        return true;
    case AKEYCODE_DPAD_UP:
        button = input::GamepadButton::DpadUp;
        return true;
    case AKEYCODE_DPAD_DOWN:
        button = input::GamepadButton::DpadDown;
        return true;
    case AKEYCODE_DPAD_LEFT:
        button = input::GamepadButton::DpadLeft;
        return true;
    case AKEYCODE_DPAD_RIGHT:
        button = input::GamepadButton::DpadRight;
        return true;
    default:
        return false;
    }
}

} // namespace haylen::platform::android
