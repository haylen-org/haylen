#include "ui/components/touch/PointerTracker.hpp"

namespace haylen::ui {

void PointerTracker::follow(const PointerEvent& event) noexcept {
    switch (event.kind) {
    case PointerEvent::Kind::Down:
        if (!position) {
            position = event.position;
            startPosition = event.position;
            device = event.device;
            pointer = event.id;
            landed = true;
        }
        break;
    case PointerEvent::Kind::Move:
        if (isHolding(event)) {
            position = event.position;
        }
        break;
    case PointerEvent::Kind::Up:
        if (isHolding(event)) {
            position.reset();
        }
        break;
    case PointerEvent::Kind::Cancel:
        if (isHolding(event)) {
            reset();
        }
        break;
    case PointerEvent::Kind::Wheel:
    case PointerEvent::Kind::Enter:
    case PointerEvent::Kind::Leave:
        break;
    }
}

void PointerTracker::resume(const PointerState::Press& press) noexcept {
    if (!press.isHeld()) {
        reset();
        return;
    }

    position = press.position;
    startPosition = press.start;
    device = press.device;
    pointer = press.id;
}

void PointerTracker::reset() noexcept {
    position.reset();
    landed = false;
}

} // namespace haylen::ui
