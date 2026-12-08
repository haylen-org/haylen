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
        }
        break;
    case PointerEvent::Kind::Move:
        if (isHolding(event)) {
            position = event.position;
        }
        break;
    case PointerEvent::Kind::Up:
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

void PointerTracker::reset() noexcept {
    position.reset();
}

} // namespace haylen::ui
