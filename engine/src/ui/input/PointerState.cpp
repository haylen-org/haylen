#include "haylen/ui/input/PointerState.hpp"

#include <algorithm>

namespace haylen::ui {

void PointerState::apply(const PointerEvent& event, std::uint32_t part) noexcept {
    using Kind = PointerEvent::Kind;
    switch (event.kind) {
    case Kind::Down: {
        const Press pressed{.device = event.device, .id = event.id, .button = event.button, .start = event.position, .position = event.position, .startTime = event.time, .inputTime = event.inputTime, .part = part, .over = part, .clicks = std::max(1, event.clicks), .fingerLike = event.isFingerLike(), .inScroll = event.inScroll};
        if (!press || !press->down || press->cancelled) {
            press = pressed;
        } else if (event.device == PointerEvent::Device::Touch && press->device == PointerEvent::Device::Touch && !press->isFrom(event)) {
            partner = pressed;
        }

        return;
    }
    case Kind::Move:
        if (Press* moved = findPress(event); moved != nullptr && moved->down) {
            moved->position = event.position;
            moved->dragOffset = {};
            moved->over = part;
        }

        return;
    case Kind::Up:
    case Kind::Cancel: {
        Press* ended = findPress(event);
        if (ended == nullptr || !ended->down) {
            return;
        }

        ended->dragOffset = {};
        if (event.kind == Kind::Up) {
            ended->position = event.position;
            ended->over = part;
        }

        if (ended->began && event.inputTime > ended->inputTime) {
            ended->flick = (ended->position - ended->start) / static_cast<float>(event.inputTime - ended->inputTime);
        }

        ended->down = false;
        ended->cancelled = ended->cancelled || event.kind == Kind::Cancel;
        ended->tapped = !ended->cancelled && (!ended->won || ended->won == GestureArena::Gesture::Tap);
        if (ended->tapped && ended->inScroll && ended->over == ended->part && event.time - ended->startTime < kPressDelay) {
            tappedPart = ended->part;
            tapLookEnd = event.time + kTapLook;
        }

        return;
    }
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

PointerState::Press* PointerState::findPress(const PointerEvent& event) noexcept {
    if (press && press->isFrom(event)) {
        return &*press;
    }

    if (partner && partner->isFrom(event)) {
        return &*partner;
    }

    return nullptr;
}

void PointerState::win(GestureArena::Gesture gesture) noexcept {
    if (press && press->down) {
        press->won = gesture;
    }

    if (gesture == GestureArena::Gesture::Pinch && partner && partner->down) {
        partner->won = gesture;
    }
}

void PointerState::setDragOrigin(math::Vec2 origin) noexcept {
    if (press && press->down) {
        press->origin = origin;
    }
}

void PointerState::setDragOffset(math::Vec2 offset) noexcept {
    if (press && press->down) {
        press->dragOffset = offset;
    }
}

void PointerState::swipe(float seconds) noexcept {
    if (press && press->down) {
        press->swiped = seconds;
    }
}

void PointerState::rest() noexcept {
    if (press && press->down) {
        press->rested = true;
    }
}

PointerState::Look PointerState::getLook(std::uint32_t part, double now) const noexcept {
    if (press && press->isHeld() && press->part == part) {
        const double shown = press->startTime + kPressDelay;
        return press->inScroll && now < shown ? Look{.change = shown - now} : Look{.pressed = true};
    }

    return tappedPart == part && now < tapLookEnd ? Look{.pressed = true, .change = tapLookEnd - now} : Look{};
}

// The finger that stays once the first finger of a pinch lifts holds the owner on its own, still won by the pinch, so it never taps. A press that ended before the owner drew it held the owner in this frame, so it ends in the next one, whose frame shows its tap no second time.
void PointerState::settle() noexcept {
    if (partner && !partner->down) {
        partner.reset();
    }

    if (press && !press->down && press->began && !press->cancelled && !partner) {
        press->tapped = false;
        press->swiped.reset();
    } else if (press && !press->down) {
        press = partner;
        partner.reset();
    }

    if (press) {
        press->began = false;
        press->rested = false;
    }

    if (partner) {
        partner->began = false;
    }
}

void PointerState::cancelPresses() noexcept {
    for (std::optional<Press>* held : {&press, &partner}) {
        if (*held && (*held)->down) {
            (*held)->down = false;
            (*held)->cancelled = true;
        }
    }
}

void PointerState::clear() noexcept {
    press.reset();
    partner.reset();
    tappedPart.reset();
    hoverCount = 0;
    hoveredPart = 0;
    over = false;
}

} // namespace haylen::ui
