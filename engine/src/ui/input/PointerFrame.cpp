#include "haylen/ui/input/PointerFrame.hpp"

#include <algorithm>

namespace haylen::ui {

bool PointerFrame::hasAnyBegun() const noexcept {
    return std::ranges::any_of(buttons, &Button::began);
}

bool PointerFrame::isAnyDown() const noexcept {
    return std::ranges::any_of(buttons, &Button::down);
}

math::Vec2 PointerFrame::getTravel(input::MouseButton button) const noexcept {
    const Button& state = getButton(button);
    if ((!state.down && !state.lifted) || !position) {
        return {};
    }

    return *position - state.start;
}

bool PointerFrame::isDragging(input::MouseButton button, float distance) const noexcept {
    const Button& state = getButton(button);
    return state.down && state.travelSquared >= distance * distance;
}

math::Vec2 PointerFrame::getVelocity() const noexcept {
    return tracker.getVelocity(inputTime);
}

math::Vec2 PointerFrame::getSettledVelocity() const noexcept {
    return tracker.getSettledVelocity(inputTime);
}

// The places of a press of the left button that the system timed are the samples of its speed, from the place where it went down on.
void PointerFrame::apply(const Input& input) noexcept {
    device = input.device;
    pen = input.pen;
    hovering = input.hovering;
    precise = input.precise;
    const bool timed = input.time > 0.0;
    if (timed) {
        inputTime = input.time;
    }

    const bool left = input.button == input::MouseButton::Left;
    switch (input.kind) {
    case Input::Kind::Position:
        position = input.position;
        if (timed && position && buttons[0].down) {
            tracker.add(input.time, *position);
        }

        break;
    case Input::Kind::Button:
        if (left && input.down && !buttons[0].down) {
            tracker.clear();
            if (timed && position) {
                tracker.add(input.time, *position);
            }
        }

        if (input.down) {
            buttons[static_cast<std::size_t>(input.button)].modifiers = input.modifiers;
        }

        buttons[static_cast<std::size_t>(input.button)].down = input.down;
        if (input.cancelled) {
            cancel(buttons[static_cast<std::size_t>(input.button)]);
        }

        break;
    }
}

// A press that the lost focus ends never lets go, so nothing that held it clicks.
void PointerFrame::clear() noexcept {
    position.reset();
    for (Button& button : buttons) {
        cancel(button);
    }
}

void PointerFrame::cancel(Button& button) noexcept {
    button.down = false;
    button.heldSeconds = -1.0F;
}

void PointerFrame::advance(float seconds) noexcept {
    time += seconds;
    motion = position && previous ? *position - *previous : math::Vec2{};
    previous = position;
    if (position) {
        lastPosition = *position;
    }

    for (std::size_t index = 0; index < kButtonCount; ++index) {
        Button& button = buttons[index];
        button.began = button.down && button.heldSeconds < 0.0F;
        button.lifted = !button.down && button.heldSeconds >= 0.0F;
        if (!button.down) {
            button.heldSeconds = -1.0F;
        } else {
            button.heldSeconds = button.began ? 0.0F : button.heldSeconds + seconds;
        }

        button.clicks = 0;
        if (button.began) {
            const math::Vec2 fromLast = position ? *position - button.start : math::Vec2{};

            // A press that dragged far, such as a flick that scrolls, is no part of a series.
            const input::PressSeries::Limits& limits = pressSeries.get(isFingerLike());
            const bool stayed = seriesCounts[index] > 0 && button.travelSquared <= limits.distance * limits.distance;
            const bool series = stayed && limits.joins(time - pressTimes[index], fromLast);
            seriesCounts[index] = series ? seriesCounts[index] + 1 : 1;
            button.clicks = seriesCounts[index];
            button.series = seriesCounts[index];
            button.start = lastPosition;
            button.travelSquared = 0.0F;
            pressTimes[index] = time;
        } else if (button.down && position) {
            button.travelSquared = std::max(button.travelSquared, (*position - button.start).getLengthSquared());
        }
    }
}

} // namespace haylen::ui
