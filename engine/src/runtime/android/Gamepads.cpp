#include "runtime/android/Gamepads.hpp"

#include <android/input.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <initializer_list>
#include <limits>
#include <optional>
#include <utility>

#include "core/EmbeddedFiles.hpp"
#include "runtime/GamepadVendors.hpp"

namespace haylen::platform::android {

Gamepads::Gamepads(std::shared_ptr<Jni> value) : jni(std::move(value)), mappings(core::EmbeddedFiles::getAndroidGamepadMappings()) {
    const jclass gamepads = jni->findClass("dev/haylen/HaylenGamepads");
    rumbleMethod = jni->findMethod(gamepads, "rumble", "(IFFJ)V");
}

void Gamepads::enableAxes() {
    for (const std::int32_t axis : {AMOTION_EVENT_AXIS_Z, AMOTION_EVENT_AXIS_RZ, AMOTION_EVENT_AXIS_LTRIGGER, AMOTION_EVENT_AXIS_RTRIGGER, AMOTION_EVENT_AXIS_BRAKE, AMOTION_EVENT_AXIS_GAS, AMOTION_EVENT_AXIS_HAT_X, AMOTION_EVENT_AXIS_HAT_Y}) {
        GameActivityPointerAxes_enableAxis(axis);
    }
}

bool Gamepads::takesKey(const GameActivityKeyEvent& event) {
    if (!isController(event.deviceId, event.source)) {
        return false;
    }

    {
        const std::scoped_lock lock(mutex);
        if (controllers.findMappedAxes(event.deviceId) != nullptr) {
            return toMappedKey(event.keyCode).has_value();
        }
    }

    input::GamepadButton button{};
    return isTrigger(event.keyCode) || toButton(event.keyCode, button);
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

GamepadMappings::Identity Gamepads::describe(std::int32_t vendor, std::int32_t product, std::int32_t keys, std::span<const float> axes) {
    GamepadMappings::Identity identity{.vendor = static_cast<std::uint16_t>(vendor), .product = static_cast<std::uint16_t>(product), .keys = static_cast<std::uint32_t>(keys), .axes = {}};
    for (std::size_t index = 0; index + 2 < axes.size(); index += 3) {
        identity.axes.push_back({.id = static_cast<std::int32_t>(axes[index]), .minimum = axes[index + 1], .maximum = axes[index + 2]});
    }
    return identity;
}

// GameActivity copies an axis only once it is enabled, on the thread of the views, which also adds the controllers.
void Gamepads::add(std::int32_t device, std::string name, GamepadMappings::Identity identity, bool analogTriggers) {
    std::optional<GamepadMapping> mapping = mappings.find(identity);
    std::vector<GamepadMappings::Axis> axes = GamepadMappings::order(std::move(identity.axes));
    if (mapping) {
        for (const GamepadMappings::Axis& axis : axes) {
            GameActivityPointerAxes_enableAxis(axis.id);
        }
    }

    const std::scoped_lock lock(mutex);
    controllers.add(device, {.name = std::move(name), .labels = GamepadVendors::getLabels(identity.vendor), .vendor = identity.vendor, .product = identity.product, .analogTriggers = analogTriggers, .mapping = std::move(mapping), .axes = std::move(axes)});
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
    if (controllers.findMappedAxes(event.deviceId) != nullptr) {
        if (const std::optional<std::size_t> key = toMappedKey(event.keyCode)) {
            controllers.pressMapped(event.deviceId, *key, down);
        }
        return true;
    }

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
    const std::scoped_lock lock(mutex);
    if (const std::vector<GamepadMappings::Axis>* mapped = controllers.findMappedAxes(event.deviceId)) {
        values.clear();
        for (const GamepadMappings::Axis& axis : *mapped) {
            values.push_back(value(axis.id));
        }
        controllers.moveMapped(event.deviceId, values, value(AMOTION_EVENT_AXIS_HAT_X), value(AMOTION_EVENT_AXIS_HAT_Y));
        return;
    }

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
    controllers.move(event.deviceId, motion);
}

std::optional<std::size_t> Gamepads::toMappedKey(std::int32_t code) noexcept {
    constexpr std::array<std::pair<std::int32_t, std::size_t>, 22> kKeys{{
        {AKEYCODE_BUTTON_A, 0}, {AKEYCODE_DPAD_CENTER, 0}, {AKEYCODE_BUTTON_B, 1}, {AKEYCODE_BUTTON_X, 2}, {AKEYCODE_BUTTON_Y, 3}, {AKEYCODE_BACK, 4}, {AKEYCODE_BUTTON_SELECT, 4}, {AKEYCODE_BUTTON_MODE, 5}, {AKEYCODE_MENU, 6}, {AKEYCODE_BUTTON_START, 6}, {AKEYCODE_BUTTON_THUMBL, 7}, {AKEYCODE_BUTTON_THUMBR, 8}, {AKEYCODE_BUTTON_L1, 9}, {AKEYCODE_BUTTON_R1, 10}, {AKEYCODE_DPAD_UP, GamepadMapping::kDpadUp}, {AKEYCODE_DPAD_DOWN, GamepadMapping::kDpadDown}, {AKEYCODE_DPAD_LEFT, GamepadMapping::kDpadLeft}, {AKEYCODE_DPAD_RIGHT, GamepadMapping::kDpadRight}, {AKEYCODE_BUTTON_L2, 15}, {AKEYCODE_BUTTON_R2, 16}, {AKEYCODE_BUTTON_C, 17}, {AKEYCODE_BUTTON_Z, 18},
    }};
    if (code >= AKEYCODE_BUTTON_1 && code <= AKEYCODE_BUTTON_16) {
        return 20 + static_cast<std::size_t>(code - AKEYCODE_BUTTON_1);
    }

    const auto found = std::ranges::find(kKeys, code, &std::pair<std::int32_t, std::size_t>::first);
    return found == kKeys.end() ? std::nullopt : std::optional(found->second);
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
