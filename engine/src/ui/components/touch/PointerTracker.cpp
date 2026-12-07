#include "ui/components/touch/PointerTracker.hpp"

#include <optional>

#include "haylen/input/Input.hpp"
#include "haylen/ui/Context.hpp"

namespace haylen::ui {

bool PointerTracker::isLifted(const input::Touch& touch) noexcept {
    return touch.phase == input::TouchPhase::Ended || touch.phase == input::TouchPhase::Cancelled;
}

const input::Touch* PointerTracker::findFinger(const input::Input& devices, std::uint64_t id) noexcept {
    const input::Touch* control = devices.findControlTouch(id);
    return control != nullptr ? control : devices.findTouch(id);
}

std::optional<math::Vec2> PointerTracker::update(Context& context, const math::Rect& bounds, bool slideIn) {
    const input::Input& devices = context.getInput();
    if (touchId) {
        const input::Touch* touch = findFinger(devices, *touchId);
        const bool left = touch == nullptr || isLifted(*touch) || (slideIn && !bounds.contains(context.toUi(touch->position)));
        if (!left) {
            if (!slideIn) {
                context.holdFinger(*touchId);
            }

            return context.toUi(touch->position);
        }

        touchId.reset();

        if (!slideIn) {
            return std::nullopt;
        }
    }

    if (mouseHeld) {
        const bool left = !devices.isMouseDown(input::MouseButton::Left) || (slideIn && !bounds.contains(context.toUi(devices.getMousePosition())));
        if (!left) {
            context.holdMouse();
            return context.toUi(devices.getMousePosition());
        }

        mouseHeld = false;

        if (!slideIn) {
            return std::nullopt;
        }
    }

    // A finger that lands on the control takes it, since the fingers that land on touch controls belong to them, and with sliding fingers so does one that is down anywhere and moves onto it, unless another control holds it.
    for (const input::Touch& touch : devices.getControlTouches()) {
        if (take(context, touch, bounds, slideIn)) {
            return startPosition;
        }
    }

    if (slideIn) {
        for (const input::Touch& touch : devices.getTouches()) {
            if (take(context, touch, bounds, slideIn)) {
                return startPosition;
            }
        }
    }

    const bool fingersDown = !devices.getTouches().empty() || !devices.getControlTouches().empty();
    const bool mouseTakes = slideIn ? devices.isMouseDown(input::MouseButton::Left) : devices.isMousePressed(input::MouseButton::Left);
    if (!fingersDown && mouseTakes && bounds.contains(context.toUi(devices.getMousePosition()))) {
        mouseHeld = true;
        startPosition = context.toUi(devices.getMousePosition());
        context.holdMouse();
        return startPosition;
    }

    return std::nullopt;
}

bool PointerTracker::take(Context& context, const input::Touch& touch, const math::Rect& bounds, bool slideIn) {
    const math::Vec2 position = context.toUi(touch.position);
    const bool takes = slideIn ? !isLifted(touch) && !context.isFingerHeld(touch.id) : touch.phase == input::TouchPhase::Began;
    if (!takes || !bounds.contains(position)) {
        return false;
    }

    touchId = touch.id;
    startPosition = position;
    if (!slideIn) {
        context.holdFinger(touch.id);
    }

    return true;
}

void PointerTracker::reset() noexcept {
    touchId.reset();
    mouseHeld = false;
}

} // namespace haylen::ui
