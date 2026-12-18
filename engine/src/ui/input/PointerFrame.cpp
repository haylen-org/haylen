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

void PointerFrame::apply(const Input& input) noexcept {
    device = input.device;
    switch (input.kind) {
    case Input::Kind::Position:
        position = input.position;
        break;
    case Input::Kind::Button:
        buttons[static_cast<std::size_t>(input.button)].down = input.down;
        break;
    case Input::Kind::Wheel:
        break;
    }
}

// A press that the lost focus ends never lets go, so nothing that held it clicks.
void PointerFrame::clear() noexcept {
    position.reset();
    for (Button& button : buttons) {
        button.down = false;
        button.heldSeconds = -1.0F;
    }
}

// Follows how Dear ImGui advances its mouse in a frame, so both read the same press.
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
            const bool series = static_cast<float>(time - pressTimes[index]) < kClickSeconds && fromLast.getLengthSquared() < kClickDistance * kClickDistance;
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
