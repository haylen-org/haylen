#include "haylen/input/PointerEmulation.hpp"

#include <algorithm>

#include "haylen/graphics/Viewport.hpp"
#include "haylen/input/Input.hpp"
#include "haylen/input/Settings.hpp"

namespace haylen::input {

bool PointerEmulation::isMouseAsTouch() const {
    return input.findSetting(&Settings::mouseAsTouch).value_or(mouseAsTouch);
}

void PointerEmulation::setMouseAsTouch(bool value) noexcept {
    mouseAsTouch = value;
}

bool PointerEmulation::isTouchAsMouse() const {
    return input.findSetting(&Settings::touchAsMouse).value_or(touchAsMouse);
}

void PointerEmulation::setTouchAsMouse(bool value) noexcept {
    touchAsMouse = value;
}

void PointerEmulation::releaseAll() noexcept {
    mouseFingerDown = false;
    mouseFinger.reset();
}

// A press keeps the device it started as until it ends, also when the app changes the emulation meanwhile, so nothing stays held.
std::span<const platform::Event> PointerEmulation::convert(const platform::Event& event, const graphics::Viewport& viewport) {
    count = 0;
    if (event.isPointerOfProvidedDisplay()) {
        return {&event, 1};
    }

    switch (event.type) {
    case platform::Event::Type::MouseDown:
    case platform::Event::Type::MouseUp:
    case platform::Event::Type::MouseMove:
        if (mouseFingerDown || isMouseAsTouch()) {
            return convertMouse(event);
        }

        break;
    case platform::Event::Type::TouchBegan:
    case platform::Event::Type::TouchMoved:
    case platform::Event::Type::TouchEnded:
    case platform::Event::Type::TouchCancelled:
        if (mouseFinger || isTouchAsMouse()) {
            return convertTouch(event, viewport);
        }

        break;
    default:
        break;
    }

    return {&event, 1};
}

// The left button and the moves while it is held become one finger, the moves without a button vanish as touch screens have no hover, and the other buttons stay mouse buttons. A release whose press came before the emulation stays a mouse release.
std::span<const platform::Event> PointerEmulation::convertMouse(const platform::Event& event) {
    if (event.type != platform::Event::Type::MouseMove && event.mouseButton != MouseButton::Left) {
        return {&event, 1};
    }

    platform::Event::Type type = platform::Event::Type::TouchMoved;
    if (event.type == platform::Event::Type::MouseDown) {
        type = platform::Event::Type::TouchBegan;
        mouseFingerDown = true;
    } else if (!mouseFingerDown) {
        return event.type == platform::Event::Type::MouseUp ? std::span<const platform::Event>{&event, 1} : std::span<const platform::Event>{};
    } else if (event.type == platform::Event::Type::MouseUp) {
        type = platform::Event::Type::TouchEnded;
        mouseFingerDown = false;
    }

    platform::Event& touch = converted[count++];
    touch = platform::Event{};
    touch.type = type;
    touch.modifiers = event.modifiers;
    touch.touchCount = 1;
    touch.touches[0] = {.id = kMouseTouchId, .position = event.position, .changed = true};
    return {converted.data(), count};
}

// The first finger of the app down drives the mouse until it lifts, and its mouse events come before the touch event, so the touch screen stays the last device the app used. The mouse leaves when the finger lifts, as a touch screen has no hover, so the next finger to land moves the mouse there without a jump. A finger that lands on a touch control belongs to the touch controls and drives no mouse.
std::span<const platform::Event> PointerEmulation::convertTouch(const platform::Event& event, const graphics::Viewport& viewport) {
    const std::span<const platform::TouchPoint> points(event.touches.data(), event.touchCount);
    const auto landsForApp = [this, &viewport](const platform::TouchPoint& point) { return point.changed && !input.isOnControl(viewport.toDesign(point.position)); };
    if (!mouseFinger && event.type == platform::Event::Type::TouchBegan) {
        if (const auto first = std::ranges::find_if(points, landsForApp); first != points.end()) {
            mouseFinger = first->id;
            addMouse(platform::Event::Type::MouseMove, first->position);
            addMouse(platform::Event::Type::MouseDown, first->position);
        }
    } else if (mouseFinger) {
        const auto finger = std::ranges::find_if(points, [this](const platform::TouchPoint& point) { return point.changed && point.id == *mouseFinger; });
        if (finger != points.end() && event.type != platform::Event::Type::TouchBegan) {
            addMouse(platform::Event::Type::MouseMove, finger->position);

            if (event.type != platform::Event::Type::TouchMoved) {
                addMouse(platform::Event::Type::MouseUp, finger->position);
                addMouse(platform::Event::Type::MouseLeave, finger->position);
                mouseFinger.reset();
            }
        }
    }

    converted[count++] = event;
    return {converted.data(), count};
}

void PointerEmulation::addMouse(platform::Event::Type type, math::Vec2 position) {
    platform::Event& mouse = converted[count++];
    mouse = platform::Event{};
    mouse.type = type;
    mouse.mouseButton = MouseButton::Left;
    mouse.fromTouch = true;
    mouse.position = position;
}

} // namespace haylen::input
