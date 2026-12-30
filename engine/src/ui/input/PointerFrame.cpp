#include "haylen/ui/input/PointerFrame.hpp"

#include <algorithm>
#include <optional>
#include <utility>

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

math::Vec2 PointerFrame::getLatestTravel() const noexcept {
    const Button& left = getButton();
    return (left.down || left.lifted) && latest ? *latest - left.start : math::Vec2{};
}

math::Vec2 PointerFrame::getDragOffset(double refresh) const noexcept {
    return isDown() ? tracker.findDragOffset(refresh) : math::Vec2{};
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
        latest = input.position;
        if (timed && latest && buttons[0].down) {
            tracker.add(input.time, *latest);
        }

        break;
    case Input::Kind::Button:
        if (left && input.down && !buttons[0].down) {
            tracker.clear();
            if (timed && latest) {
                tracker.add(input.time, *latest);
            }
        }

        if (left && !input.down && buttons[0].down) {
            liftTime = input.time;
        }

        if (input.down) {
            buttons[static_cast<std::size_t>(input.button)].start = latest.value_or(lastPosition);
            buttons[static_cast<std::size_t>(input.button)].modifiers = input.modifiers;
            buttons[static_cast<std::size_t>(input.button)].cancelled = false;
        }

        buttons[static_cast<std::size_t>(input.button)].down = input.down;
        if (input.cancelled) {
            cancel(buttons[static_cast<std::size_t>(input.button)]);
        }

        break;
    case Input::Kind::Handover: {
        const math::Vec2 jump = latest && input.position ? *input.position - *latest : math::Vec2{};
        latest = input.position;
        previous = previous ? std::optional(*previous + jump) : previous;
        buttons[0].start += jump;
        pendingHandover += jump;
        tracker.clear();
        if (timed && latest) {
            tracker.add(input.time, *latest);
        }

        break;
    }
    case Input::Kind::Taken:
        buttons[static_cast<std::size_t>(input.button)].cancelled = true;
        break;
    }
}

// A press that the lost focus ends never lets go, so nothing that held it clicks.
void PointerFrame::clear() noexcept {
    latest.reset();
    for (Button& button : buttons) {
        cancel(button);
    }
}

void PointerFrame::cancel(Button& button) noexcept {
    button.cancelled = button.cancelled || button.down || button.heldSeconds >= 0.0F;
    button.down = false;
    button.heldSeconds = -1.0F;
}

void PointerFrame::advance(float seconds) noexcept {
    time += seconds;
    handover = std::exchange(pendingHandover, {});
    const bool lands = buttons[0].down && buttons[0].heldSeconds < 0.0F && isFingerLike();
    position = lands ? std::optional(buttons[0].start) : latest;
    previous = lands ? position : previous;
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
            button.clicks = counters[index].press(time, lastPosition, pressSeries.get(isFingerLike()));
            button.series = button.clicks;
            button.travelSquared = 0.0F;
        } else if (button.down && position) {
            button.travelSquared = std::max(button.travelSquared, (*position - button.start).getLengthSquared());
            counters[index].move(*position);
        }
    }
}

} // namespace haylen::ui
