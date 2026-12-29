#include "haylen/input/Input.hpp"

#include <algorithm>
#include <cmath>
#include <format>
#include <stdexcept>
#include <utility>

#include "haylen/graphics/Viewport.hpp"
#include "haylen/input/ActionMap.hpp"
#include "haylen/input/ControlPath.hpp"
#include "haylen/input/GestureRecognizer.hpp"
#include "haylen/platform/Event.hpp"
#include "haylen/platform/InputClock.hpp"

namespace haylen::input {

const GamepadState Input::kDisconnectedGamepad{};

std::size_t Input::keyIndex(Key key) noexcept {
    return static_cast<std::size_t>(key);
}

std::size_t Input::buttonIndex(MouseButton button) noexcept {
    return static_cast<std::size_t>(button);
}

float Input::applyDeadzone(float value, float threshold) noexcept {
    const float magnitude = std::fabs(value);
    if (magnitude <= threshold) {
        return 0.0F;
    }

    return std::copysign((magnitude - threshold) / (1.0F - threshold), value);
}

core::Connection Input::listen(Listener listener, core::Lifetime owner) {
    return listeners.connect(std::move(listener), {.priority = 0, .once = false, .owner = std::move(owner), .queue = nullptr});
}

void Input::dispatch(const platform::Event& event) {
    listeners.emitToAll(event);
}

void Input::removeAll() noexcept {
    listeners.clear();
    actionSources.clear();
    triggers.clear();
    gamepadMappings.clear();
    filters.clear();
    recognizers.clear();
    glyphSets.clear();
}

void Input::handleEvent(const platform::Event& event, const graphics::Viewport& viewport) {
    // The pointer of a display that a plugin provides keeps the points of that display, so only its scroll adds up, apart from the pointer of the window.
    if (event.isPointerOfProvidedDisplay()) {
        if (event.type == platform::Event::Type::MouseScroll) {
            addDisplayScroll(event.display, event.preciseScroll ? event.scroll / kPointsPerLine : event.scroll);
        }

        return;
    }

    switch (event.type) {
    case platform::Event::Type::KeyDown:
        if (keyIndex(event.key) < Controls::kKeyCount && !event.repeat) {
            keysDown.set(keyIndex(event.key));
            keysPressed.set(keyIndex(event.key));
        }

        modifiers = event.modifiers;

        if (!event.repeat && !event.typedOnScreen) {
            lastDevice = InputDevice::KeyboardMouse;
        }

        break;
    case platform::Event::Type::KeyUp:
        if (keyIndex(event.key) < Controls::kKeyCount) {
            keysDown.reset(keyIndex(event.key));
            keysReleased.set(keyIndex(event.key));
        }

        modifiers = event.modifiers;
        break;
    case platform::Event::Type::Character:
        text.push_back(event.character);
        break;
    case platform::Event::Type::MouseDown:
        mouseDown.set(buttonIndex(event.mouseButton));
        mousePressed.set(buttonIndex(event.mouseButton));
        mouseFramebufferPosition = event.position;
        mouseReported = true;
        mousePosition = viewport.toDesign(event.position);
        lastDevice = InputDevice::KeyboardMouse;
        if (event.mouseButton == MouseButton::Left) {
            mousePress = land(0, mousePosition, event);
        }

        break;
    case platform::Event::Type::MouseUp:
        mouseDown.reset(buttonIndex(event.mouseButton));
        mouseReleased.set(buttonIndex(event.mouseButton));
        mouseFramebufferPosition = event.position;
        mouseReported = true;
        mousePosition = viewport.toDesign(event.position);
        if (event.mouseButton == MouseButton::Left && mousePress && mousePress->isActive()) {
            follow(*mousePress, mousePosition, event);
            lift(*mousePress, TouchPhase::Ended);
        }

        break;
    case platform::Event::Type::MouseMove: {
        // A move without a delta of its own counts from the last position only while the pointer stayed inside a window that did not change, so a pointer that comes back elsewhere does not jump.
        const math::Vec2 previous = mousePosition;
        const bool follows = std::exchange(mouseReported, true) && mouseInside;
        mouseFramebufferPosition = event.position;
        mousePosition = viewport.toDesign(event.position);
        if (!event.delta.isZero()) {
            mouseDelta += event.delta / viewport.getPixelsPerUnit();
        } else if (follows) {
            mouseDelta += mousePosition - previous;
        }

        mouseRawDelta += event.rawDelta;
        mouseInside = true;
        if (mousePress && mousePress->isActive()) {
            follow(*mousePress, mousePosition, event);
        }

        break;
    }
    case platform::Event::Type::MouseScroll:
        mouseScroll += event.preciseScroll ? event.scroll / kPointsPerLine : event.scroll;
        break;
    case platform::Event::Type::Rotary:
        rotary += event.rotation;
        break;
    case platform::Event::Type::MouseEnter:
        mouseInside = true;
        break;
    case platform::Event::Type::MouseLeave:
        mouseInside = false;
        break;
    case platform::Event::Type::TouchBegan:
    case platform::Event::Type::TouchMoved:
    case platform::Event::Type::TouchEnded:
    case platform::Event::Type::TouchCancelled:
        handleTouches(event, viewport);
        lastDevice = InputDevice::Touch;
        break;
    default:
        break;
    }
}

void Input::handleTouches(const platform::Event& event, const graphics::Viewport& viewport) {
    for (std::size_t index = 0; index < event.touchCount; ++index) {
        const platform::TouchPoint& point = event.touches[index];
        if (!point.changed) {
            continue;
        }

        // A platform may give a new finger the id of a touch that ended this frame, so only a touch that is still down answers to an id.
        const math::Vec2 position = viewport.toDesign(point.position);
        Touch* found = findActiveTouch(point.id);

        if (event.type == platform::Event::Type::TouchBegan) {
            if (found == nullptr) {
                std::vector<Touch>& owner = isOnControl(position) ? controlTouches : touches;
                owner.push_back(land(point.id, position, event));
            }

            continue;
        }

        if (found == nullptr) {
            continue;
        }

        // The previous position stays where the frame started, so every move of the frame adds up in the delta, and starts over at the first report after the window changed.
        follow(*found, position, event);
        if (!std::exchange(found->reported, true)) {
            found->previousPosition = position;
        }

        if (event.type != platform::Event::Type::TouchMoved) {
            lift(*found, event.type == platform::Event::Type::TouchEnded ? TouchPhase::Ended : TouchPhase::Cancelled);
        }
    }
}

Touch Input::land(std::uint64_t id, math::Vec2 position, const platform::Event& event) noexcept {
    const std::uint64_t time = event.time != 0 ? event.time : platform::InputClock::now();
    return {.id = id, .position = position, .startPosition = position, .previousPosition = position, .startTime = time, .time = time};
}

void Input::follow(Touch& touch, math::Vec2 position, const platform::Event& event) noexcept {
    touch.position = position;
    touch.travel = std::max(touch.travel, math::Vec2::distance(touch.startPosition, position));
    touch.time = event.time != 0 ? event.time : platform::InputClock::now();
    touch.phase = touch.phase == TouchPhase::Began ? TouchPhase::Began : TouchPhase::Moved;
}

void Input::lift(Touch& touch, TouchPhase phase) noexcept {
    touch.duration = static_cast<float>(platform::InputClock::toSeconds(std::max(touch.time, touch.startTime) - touch.startTime));
    touch.phase = phase;
}

Touch* Input::findActiveTouch(std::uint64_t id) noexcept {
    for (std::vector<Touch>* owner : {&touches, &controlTouches}) {
        const auto found = std::ranges::find_if(*owner, [id](const Touch& touch) { return touch.id == id && touch.isActive(); });
        if (found != owner->end()) {
            return &*found;
        }
    }

    return nullptr;
}

void Input::setControlAreas(std::span<const math::Rect2D> areas) {
    controlAreas.assign(areas.begin(), areas.end());
}

bool Input::isOnControl(math::Vec2 position) const noexcept {
    return std::ranges::any_of(controlAreas, [position](const math::Rect2D& area) { return area.contains(position); });
}

void Input::updateGamepads(std::span<const GamepadState> states) {
    // The current states become the previous ones by swapping, and each slot takes the whole state in the memory of its last name, so an ordinary frame allocates nothing.
    previousGamepads.swap(gamepads);

    for (std::size_t index = 0; index < kMaxGamepads; ++index) {
        gamepads[index] = index < states.size() ? states[index] : kDisconnectedGamepad;
        findPresses(index);
        hideButtons(index);
    }

    // Only a press makes the gamepad the last used device, so a button or stick held meanwhile never takes over from a later key press or touch.
    for (std::size_t index = 0; index < kMaxGamepads; ++index) {
        if (gamepads[index].connected && hasGamepadPress(index)) {
            lastDevice = InputDevice::Gamepad;
        }
    }
}

void Input::hideHeldButtons() noexcept {
    for (std::size_t index = 0; index < kMaxGamepads; ++index) {
        for (std::size_t slot = 0; slot < Controls::kGamepadButtonCount; ++slot) {
            hiddenButtons[index].set(slot, gamepads[index].buttons[slot]);
        }

        pressedButtons[index].reset();
        hideButtons(index);
    }
}

// The count tells of a press that began and ended between two readings of a gamepad that stayed connected, and a button that is down after it was up is a press also where the platform counts none.
void Input::findPresses(std::size_t index) noexcept {
    const GamepadState& state = gamepads[index];
    const GamepadState& previous = previousGamepads[index];
    for (std::size_t slot = 0; slot < Controls::kGamepadButtonCount; ++slot) {
        const bool counted = previous.connected && state.presses[slot] != previous.presses[slot];
        const bool wentDown = state.buttons[slot] && !previous.buttons[slot] && !hiddenButtons[index].test(slot);
        pressedButtons[index].set(slot, state.connected && (counted || wentDown));
    }
}

// A hidden button shows again once it is let go or pressed again, and a gamepad that disconnects lets go of every one.
void Input::hideButtons(std::size_t index) noexcept {
    GamepadState& state = gamepads[index];
    std::bitset<Controls::kGamepadButtonCount>& hidden = hiddenButtons[index];
    for (std::size_t slot = 0; slot < Controls::kGamepadButtonCount; ++slot) {
        if (!state.connected || !state.buttons[slot] || pressedButtons[index].test(slot)) {
            hidden.reset(slot);
        }

        state.buttons[slot] = state.buttons[slot] && !hidden.test(slot);
    }
}

bool Input::hasGamepadPress(std::size_t index) const noexcept {
    if (pressedButtons[index].any()) {
        return true;
    }

    const GamepadState& state = gamepads[index];
    const GamepadState& previous = previousGamepads[index];
    const float threshold = getGamepadDeadzone();
    for (std::size_t slot = 0; slot < Controls::kGamepadAxisCount; ++slot) {
        if (std::fabs(state.axes[slot]) > threshold && std::fabs(previous.axes[slot]) <= threshold) {
            return true;
        }
    }

    return false;
}

// A finger lands somewhere between two frames, so its first frame counts only the time since the system felt it, and every other frame its own.
void Input::advance(float seconds, std::uint64_t now) noexcept {
    frameSeconds = seconds;
    // clang-format off
    const auto count = [seconds, now](Touch& touch) {
        if (touch.phase == TouchPhase::Began) {
            touch.duration = static_cast<float>(platform::InputClock::toSeconds(std::max(now, touch.startTime) - touch.startTime));
        } else if (touch.isActive()) {
            touch.duration += seconds;
        }
    };
    // clang-format on
    std::ranges::for_each(touches, count);
    std::ranges::for_each(controlTouches, count);
    if (mousePress) {
        count(*mousePress);
    }
}

void Input::releaseAll() noexcept {
    keysReleased |= keysDown;
    keysDown.reset();
    mouseReleased |= mouseDown;
    mouseDown.reset();
    modifiers = {};
    if (mousePress) {
        mousePress->phase = TouchPhase::Cancelled;
    }

    for (std::vector<Touch>* owner : {&touches, &controlTouches}) {
        for (Touch& touch : *owner) {
            touch.phase = TouchPhase::Cancelled;
        }
    }
}

void Input::followViewport(const graphics::Viewport& previous, const graphics::Viewport& viewport) noexcept {
    mousePosition = viewport.toDesign(mouseFramebufferPosition);
    mouseReported = false;

    for (std::vector<Touch>* owner : {&touches, &controlTouches}) {
        for (Touch& touch : *owner) {
            place(touch, previous, viewport);
            touch.reported = false;
        }
    }

    if (mousePress) {
        place(*mousePress, previous, viewport);
    }
}

void Input::place(Touch& touch, const graphics::Viewport& previous, const graphics::Viewport& viewport) noexcept {
    for (math::Vec2* point : {&touch.position, &touch.startPosition, &touch.previousPosition}) {
        *point = viewport.toDesign(previous.toFramebuffer(*point));
    }
}

void Input::addDisplayScroll(const std::string& display, math::Vec2 scroll) {
    const auto found = std::ranges::find(displayScrolls, display, &DisplayScroll::display);
    if (found != displayScrolls.end()) {
        found->scroll += scroll;
        return;
    }

    displayScrolls.push_back({.display = display, .scroll = scroll});
}

math::Vec2 Input::getMouseScroll(std::string_view display) const noexcept {
    const auto found = std::ranges::find(displayScrolls, display, &DisplayScroll::display);
    return found != displayScrolls.end() ? found->scroll : math::Vec2{};
}

// The scroll of each display goes back to nothing and keeps its entry, so the frames of a display that scrolls often allocate nothing.
void Input::endFrame() {
    for (DisplayScroll& entry : displayScrolls) {
        entry.scroll = {};
    }

    keysPressed.reset();
    keysReleased.reset();
    mousePressed.reset();
    mouseReleased.reset();
    text.clear();
    mouseDelta = {};
    mouseRawDelta = {};
    mouseScroll = {};
    rotary = 0.0F;

    for (std::vector<Touch>* owner : {&touches, &controlTouches}) {
        std::erase_if(*owner, [](const Touch& touch) { return !touch.isActive(); });

        for (Touch& touch : *owner) {
            settle(touch);
        }
    }

    if (mousePress && !mousePress->isActive()) {
        mousePress.reset();
    } else if (mousePress) {
        settle(*mousePress);
    }
}

void Input::settle(Touch& touch) noexcept {
    touch.phase = TouchPhase::Stationary;
    touch.previousPosition = touch.position;
    touch.began = false;
}

bool Input::isKeyDown(Key key) const noexcept {
    return keyIndex(key) < Controls::kKeyCount && keysDown.test(keyIndex(key));
}

bool Input::isKeyPressed(Key key) const noexcept {
    return keyIndex(key) < Controls::kKeyCount && keysPressed.test(keyIndex(key));
}

bool Input::isKeyReleased(Key key) const noexcept {
    return keyIndex(key) < Controls::kKeyCount && keysReleased.test(keyIndex(key));
}

bool Input::isMouseDown(MouseButton button) const noexcept {
    return mouseDown.test(buttonIndex(button));
}

bool Input::isMousePressed(MouseButton button) const noexcept {
    return mousePressed.test(buttonIndex(button));
}

bool Input::isMouseReleased(MouseButton button) const noexcept {
    return mouseReleased.test(buttonIndex(button));
}

const Touch* Input::findTouch(std::uint64_t id) const noexcept {
    const auto found = std::find_if(touches.begin(), touches.end(), [id](const Touch& candidate) { return candidate.id == id; });
    return found == touches.end() ? nullptr : &*found;
}

const Touch* Input::findControlTouch(std::uint64_t id) const noexcept {
    const auto found = std::ranges::find_if(controlTouches, [id](const Touch& candidate) { return candidate.id == id; });
    return found == controlTouches.end() ? nullptr : &*found;
}

const GamepadState& Input::getGamepad(std::size_t index) const noexcept {
    return index < kMaxGamepads ? gamepads[index] : kDisconnectedGamepad;
}

std::string Input::findGlyph(std::string_view binding, std::uint32_t gamepad) {
    static_cast<void>(ActionMap::Binding::require(binding));
    if (gamepad == 0 || gamepad > kMaxGamepads) {
        throw std::invalid_argument(std::format("A glyph shows the control of a gamepad from 1 to {}, while it was asked for gamepad {}.", kMaxGamepads, gamepad));
    }

    const GamepadState& state = gamepads[gamepad - 1];
    return glyphSets.find({.binding = binding, .gamepad = gamepad, .labels = state.labels, .gamepadName = state.name});
}

bool Input::isGamepadDown(std::size_t index, GamepadButton button) const noexcept {
    return index < kMaxGamepads && gamepads[index].buttons[static_cast<std::size_t>(button)];
}

bool Input::isGamepadPressed(std::size_t index, GamepadButton button) const noexcept {
    const auto slot = static_cast<std::size_t>(button);
    return index < kMaxGamepads && pressedButtons[index].test(slot);
}

bool Input::isGamepadReleased(std::size_t index, GamepadButton button) const noexcept {
    const auto slot = static_cast<std::size_t>(button);
    if (index >= kMaxGamepads) {
        return false;
    }

    const bool down = gamepads[index].buttons[slot];
    const bool wasDown = previousGamepads[index].buttons[slot];
    const bool pressed = pressedButtons[index].test(slot);
    return wasDown ? !down || pressed : pressed && !down;
}

bool Input::isActive() const noexcept {
    if (keysDown.any() || keysReleased.any() || mouseDown.any() || mouseReleased.any() || !touches.empty() || !controlTouches.empty()) {
        return true;
    }

    for (std::size_t index = 0; index < kMaxGamepads; ++index) {
        if (isGamepadActive(index)) {
            return true;
        }
    }

    return std::ranges::any_of(devices, &Input::isDeviceActive);
}

// A device asks for the frames while a control holds a value or changes it.
bool Input::isDeviceActive(const DeviceState& device) noexcept {
    for (std::size_t index = 0; index < device.values.size(); ++index) {
        if (!device.values[index].isZero() || device.values[index] != device.previousValues[index]) {
            return true;
        }
    }

    return false;
}

void Input::addDevice(DeviceState device) {
    device.values.assign(device.controls.size(), math::Vec4{});
    device.previousValues.assign(device.controls.size(), math::Vec4{});
    devices.push_back(std::move(device));
}

void Input::removeDevice(HaylenHandle id) noexcept {
    std::erase_if(devices, [id](const DeviceState& device) { return device.id == id; });
}

void Input::updateDevice(HaylenHandle id, std::span<const math::Vec4> values) noexcept {
    const auto found = std::ranges::find(devices, id, &DeviceState::id);
    if (found == devices.end()) {
        return;
    }

    found->previousValues.swap(found->values);
    std::ranges::copy(values.first(std::min(values.size(), found->values.size())), found->values.begin());
}

const DeviceState* Input::findDevice(HaylenHandle id) const noexcept {
    const auto found = std::ranges::find(devices, id, &DeviceState::id);
    return found != devices.end() ? &*found : nullptr;
}

std::optional<Input::ControlValue> Input::findControl(std::string_view path) const {
    return readControl(path).value;
}

bool Input::isControlDown(std::string_view path) const {
    return readControl(path).down;
}

bool Input::isControlPressed(std::string_view path) const {
    const ControlReading reading = readControl(path);
    return reading.down && !reading.wasDown;
}

bool Input::isControlReleased(std::string_view path) const {
    const ControlReading reading = readControl(path);
    return !reading.down && reading.wasDown;
}

// Every device of the layout holds the control, so the reading takes the value that lies farthest from 0 and holds the control down while any device does.
Input::ControlReading Input::readControl(std::string_view path) const {
    const ControlPath parsed = ControlPath::parse(path);
    ControlReading reading;
    for (const DeviceState& device : devices) {
        if (device.layout != parsed.layout) {
            continue;
        }

        const auto control = std::ranges::find(device.controls, parsed.control, &DeviceState::Control::name);
        if (control == device.controls.end()) {
            continue;
        }

        const auto index = static_cast<std::size_t>(control - device.controls.begin());
        const math::Vec4 value = device.values[index];
        if (!reading.value || value.getLengthSquared() > reading.value->value.getLengthSquared()) {
            reading.value = ControlValue{.kind = control->kind, .value = value};
        }

        reading.down = reading.down || value.getLength() >= kControlDownPoint;
        reading.wasDown = reading.wasDown || device.previousValues[index].getLength() >= kControlDownPoint;
    }

    return reading;
}

bool Input::isGamepadActive(std::size_t index) const noexcept {
    const GamepadState& state = gamepads[index];
    const GamepadState& previous = previousGamepads[index];
    if (!state.connected && !previous.connected) {
        return false;
    }

    if (pressedButtons[index].any()) {
        return true;
    }

    for (std::size_t slot = 0; slot < Controls::kGamepadButtonCount; ++slot) {
        if (state.buttons[slot] || previous.buttons[slot]) {
            return true;
        }
    }

    const float threshold = getGamepadDeadzone();
    for (std::size_t slot = 0; slot < Controls::kGamepadAxisCount; ++slot) {
        if (std::fabs(state.axes[slot]) > threshold || std::fabs(previous.axes[slot]) > threshold) {
            return true;
        }
    }

    for (std::size_t slot = 0; slot < Controls::kTouchpadFingerCount; ++slot) {
        if (state.touchpad[slot].down || previous.touchpad[slot].down) {
            return true;
        }
    }

    return false;
}

float Input::getGamepadAxis(std::size_t index, GamepadAxis axis) const noexcept {
    if (index >= kMaxGamepads) {
        return 0.0F;
    }

    return applyDeadzone(gamepads[index].axes[static_cast<std::size_t>(axis)], getGamepadDeadzone());
}

math::Vec2 Input::getGamepadStick(std::size_t index, GamepadStick stick) const noexcept {
    if (index >= kMaxGamepads) {
        return {};
    }

    const auto& axes = gamepads[index].axes;
    const auto axis = [&axes](GamepadAxis which) { return axes[static_cast<std::size_t>(which)]; };
    const math::Vec2 raw = stick == GamepadStick::Right ? math::Vec2{axis(GamepadAxis::RightX), axis(GamepadAxis::RightY)} : math::Vec2{axis(GamepadAxis::LeftX), axis(GamepadAxis::LeftY)};

    // Radial dead zone keeps diagonal movement smooth, unlike per-axis clipping.
    const float magnitude = raw.getLength();
    const float threshold = getGamepadDeadzone();
    if (magnitude <= threshold) {
        return {};
    }

    const float scaled = std::min(1.0F, (magnitude - threshold) / (1.0F - threshold));
    return raw / magnitude * scaled;
}

// Gravity pushes the gamepad up out of its face while it lies flat, and leans toward the side that goes up, so the ball rolls the other way, and design space grows down.
math::Vec2 Input::getGamepadTilt(std::size_t index) const noexcept {
    if (index >= kMaxGamepads || !gamepads[index].motion.sensors.test(static_cast<std::size_t>(MotionSensor::Accelerometer))) {
        return {};
    }

    const std::array<float, 3>& acceleration = gamepads[index].motion.acceleration;
    const float length = std::sqrt(acceleration[0] * acceleration[0] + acceleration[1] * acceleration[1] + acceleration[2] * acceleration[2]);
    if (length <= 0.0F) {
        return {};
    }

    return math::Vec2{-acceleration[0] / length, acceleration[1] / length}.clampedLength(1.0F);
}

// Nothing is added when one of the numbers is refused.
core::Connection Input::addSettings(const Settings& value, const core::Lifetime& owner) {
    if (value.gamepadDeadzone) {
        requireGamepadDeadzone(*value.gamepadDeadzone);
    }

    if (value.scrollSpeed) {
        requireScrollSpeed(*value.scrollSpeed);
    }

    GestureRecognizer::Settings{}.with(value.gestures).validate();
    return settings.add(std::make_shared<const Settings>(value), owner);
}

void Input::forEachSettings(const std::function<void(const Settings& added)>& function) const {
    settings.forEach(function);
}

void Input::requireGamepadDeadzone(float value) {
    if (!(value >= 0.0F && value < 1.0F)) {
        throw std::invalid_argument("The gamepad dead zone must be at least 0 and below 1.");
    }
}

void Input::requireScrollSpeed(float value) {
    if (!(value > 0.0F && std::isfinite(value))) {
        throw std::invalid_argument("The scroll speed must be a positive number.");
    }
}

void Input::setGamepadDeadzone(float value) {
    requireGamepadDeadzone(value);
    deadzone = value;
}

void Input::setScrollSpeed(float value) {
    requireScrollSpeed(value);
    scrollSpeed = value;
}

} // namespace haylen::input
