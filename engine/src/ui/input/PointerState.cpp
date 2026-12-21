#include "haylen/ui/input/PointerState.hpp"

namespace haylen::ui {

void PointerState::apply(const PointerEvent& event, std::uint32_t part) noexcept {
    using Kind = PointerEvent::Kind;
    switch (event.kind) {
    case Kind::Down:
        if (isPressed()) {
            return;
        }

        press = Press{.device = event.device, .id = event.id, .button = event.button, .start = event.position, .position = event.position, .startTime = event.time, .part = part, .over = part, .fingerLike = event.isFingerLike()};
        return;
    case Kind::Move:
        if (press && press->isFrom(event) && press->down) {
            press->position = event.position;
            press->over = part;
        }

        return;
    case Kind::Up:
    case Kind::Cancel:
        if (!press || !press->isFrom(event) || !press->down) {
            return;
        }

        if (event.kind == Kind::Up) {
            press->position = event.position;
            press->over = part;
        }

        press->down = false;
        press->cancelled = press->cancelled || event.kind == Kind::Cancel;
        press->tapped = !press->cancelled && (!press->won || press->won == GestureArena::Gesture::Tap);
        return;
    case Kind::Enter:
        ++hoverCount;
        return;
    case Kind::Leave:
        hoverCount = hoverCount > 0 ? hoverCount - 1 : 0;
        hoveredPart = hoverCount > 0 ? hoveredPart : 0;
        return;
    case Kind::Wheel:
        return;
    }
}

void PointerState::win(GestureArena::Gesture gesture) noexcept {
    if (press && press->down) {
        press->won = gesture;
    }
}

void PointerState::settle() noexcept {
    if (!press) {
        return;
    }

    if (!press->down) {
        press.reset();
        return;
    }

    press->began = false;
}

void PointerState::clear() noexcept {
    press.reset();
    hoverCount = 0;
    hoveredPart = 0;
    over = false;
}

} // namespace haylen::ui
