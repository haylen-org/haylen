#include "runtime/HeldInput.hpp"

#include <algorithm>
#include <cstddef>
#include <utility>

namespace haylen::platform {

// A release carries no time of its own, so it reads as taken when the app hears it.
void HeldInput::follow(const Event& event) {
    switch (event.type) {
    case Event::Type::KeyDown:
        if (!event.repeat) {
            hold({.type = Event::Type::KeyUp, .key = event.key, .typedOnScreen = event.typedOnScreen, .fromBackButton = event.fromBackButton, .display = event.display});
        }

        break;
    case Event::Type::MouseDown:
        hold({.type = Event::Type::MouseUp, .mouseButton = event.mouseButton, .fromPen = event.fromPen, .pen = event.pen, .position = event.position, .output = event.output, .display = event.display});
        break;
    case Event::Type::KeyUp:
    case Event::Type::MouseUp:
        letGo(event);
        break;
    case Event::Type::MouseEnter:
    case Event::Type::MouseMove:
        if (event.output == 0 && event.display.empty()) {
            inside = true;
            insideFromPen = event.fromPen;
        }

        for (Event& release : releases) {
            if (event.type == Event::Type::MouseMove && release.type == Event::Type::MouseUp && release.output == event.output && release.display == event.display) {
                release.position = event.position;
            }
        }

        break;
    case Event::Type::MouseLeave:
        inside = inside && (event.output != 0 || !event.display.empty());
        break;
    case Event::Type::TouchBegan:
    case Event::Type::TouchMoved:
    case Event::Type::TouchEnded:
    case Event::Type::TouchCancelled:
        followTouches(event);
        break;
    default:
        break;
    }
}

// Each finger ends in an event of its own.
void HeldInput::followTouches(const Event& event) {
    for (std::size_t index = 0; index < event.touchCount; ++index) {
        const TouchPoint& point = event.touches[index];
        if (!point.changed) {
            continue;
        }

        Event release{.type = Event::Type::TouchCancelled, .touches = {point}, .touchCount = 1, .output = event.output, .display = event.display};
        if (event.type == Event::Type::TouchBegan) {
            hold(std::move(release));
        } else if (event.type == Event::Type::TouchMoved) {
            const auto held = std::ranges::find_if(releases, [&release](const Event& other) { return isSamePress(other, release); });
            if (held != releases.end()) {
                *held = std::move(release);
            }
        } else {
            letGo(release);
        }
    }
}

std::vector<Event> HeldInput::release() {
    std::vector<Event> events = std::exchange(releases, {});
    if (std::exchange(inside, false)) {
        events.push_back({.type = Event::Type::MouseLeave, .fromPen = insideFromPen});
    }

    return events;
}

void HeldInput::clear() noexcept {
    releases.clear();
    inside = false;
}

void HeldInput::hold(Event release) {
    letGo(release);
    releases.push_back(std::move(release));
}

void HeldInput::letGo(const Event& release) noexcept {
    std::erase_if(releases, [&release](const Event& held) { return isSamePress(held, release); });
}

bool HeldInput::isSamePress(const Event& first, const Event& second) noexcept {
    if (first.type != second.type || first.output != second.output || first.display != second.display) {
        return false;
    }

    switch (first.type) {
    case Event::Type::KeyUp:
        return first.key == second.key;
    case Event::Type::MouseUp:
        return first.mouseButton == second.mouseButton;
    default:
        return first.touches[0].id == second.touches[0].id;
    }
}

} // namespace haylen::platform
