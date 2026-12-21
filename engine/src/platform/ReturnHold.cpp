#include "platform/ReturnHold.hpp"

#include <algorithm>
#include <cstddef>

#include "haylen/input/Input.hpp"
#include "haylen/platform/Event.hpp"

namespace haylen::platform {

// The keys and fingers that a window stops hearing while it is away never end, so they stop counting.
void ReturnHold::cancel() noexcept {
    escapeHeld = false;
    pauseHeld = false;
    backHeld = false;
    fingers.clear();
}

void ReturnHold::handleEvent(const Event& event, float pointScale) {
    switch (event.type) {
    case Event::Type::KeyDown:
    case Event::Type::KeyUp:
        if (event.key == input::Key::Escape && event.fromBackButton) {
            backHeld = event.type == Event::Type::KeyDown;
        } else if (event.key == input::Key::Escape) {
            escapeHeld = event.type == Event::Type::KeyDown;
        } else if (event.key == input::Key::Pause) {
            pauseHeld = event.type == Event::Type::KeyDown;
        }

        return;
    case Event::Type::TouchBegan:
    case Event::Type::TouchMoved:
    case Event::Type::TouchEnded:
    case Event::Type::TouchCancelled:
        break;
    default:
        return;
    }

    for (std::size_t index = 0; index < event.touchCount; ++index) {
        const TouchPoint& point = event.touches[index];
        if (!point.changed) {
            continue;
        }

        const auto found = std::ranges::find(fingers, point.id, &Finger::id);
        if (event.type == Event::Type::TouchBegan) {
            fingers.push_back({.id = point.id, .start = point.position});
        } else if (found == fingers.end()) {
            continue;
        } else if (event.type == Event::Type::TouchMoved) {
            found->still = found->still && (point.position - found->start).getLength() <= kFingerTravel * pointScale;
        } else {
            fingers.erase(found);
        }
    }
}

// A hold completes once, and the next one starts only after every key, button and finger of it let go.
bool ReturnHold::update(float seconds, const input::Input& input) {
    if (!isHolding(input)) {
        held = 0.0F;
        completed = false;
        return false;
    }

    if (completed) {
        return false;
    }

    held += seconds;
    completed = held >= kSeconds;
    return completed;
}

float ReturnHold::getProgress() const noexcept {
    if (completed || held < kHintDelay) {
        return 0.0F;
    }

    return std::clamp((held - kHintDelay) / (kSeconds - kHintDelay), 0.0F, 1.0F);
}

// Both buttons of the combination belong to one gamepad, so two players who each hold one of them never leave the app.
bool ReturnHold::isCombinationHeld(const input::GamepadState& gamepad) noexcept {
    const bool menu = gamepad.buttons[static_cast<std::size_t>(input::GamepadButton::Start)];
    const bool options = gamepad.buttons[static_cast<std::size_t>(input::GamepadButton::Back)];
    return gamepad.connected && menu && options;
}

bool ReturnHold::isHolding(const input::Input& input) const noexcept {
    const bool keyHeld = (gestures.escape && escapeHeld) || (gestures.playPause && pauseHeld) || (gestures.back && backHeld);
    const bool fingersHeld = gestures.fingers && static_cast<int>(fingers.size()) == kFingers && std::ranges::all_of(fingers, &Finger::still);
    if (keyHeld || fingersHeld) {
        return true;
    }

    if (!gestures.gamepad) {
        return false;
    }

    for (std::size_t index = 0; index < input::Input::kMaxGamepads; ++index) {
        if (isCombinationHeld(input.getGamepad(index))) {
            return true;
        }
    }

    return false;
}

} // namespace haylen::platform
