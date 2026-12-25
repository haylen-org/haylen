#include "haylen/input/GestureRecognizer.hpp"

#include <array>
#include <cmath>
#include <numbers>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>

#include "haylen/input/Input.hpp"
#include "haylen/input/Settings.hpp"

namespace haylen::input {

const GestureRecognizer::Settings GestureRecognizer::kDefaultSettings{};

GestureRecognizer::GestureRecognizer(const Settings& value) : app(value), settings(value) {
    app.validate();
}

GestureRecognizer::Settings GestureRecognizer::Settings::with(const input::Settings::Gestures& changes) const noexcept {
    return {
        .tapMaxDuration = changes.tapMaxDuration.value_or(tapMaxDuration),
        .tapMaxMovement = changes.tapMaxMovement.value_or(tapMaxMovement),
        .doubleTapInterval = changes.doubleTapInterval.value_or(doubleTapInterval),
        .doubleTapDistance = changes.doubleTapDistance.value_or(doubleTapDistance),
        .doubleClickInterval = changes.doubleClickInterval.value_or(doubleClickInterval),
        .doubleClickDistance = changes.doubleClickDistance.value_or(doubleClickDistance),
        .longPressDuration = changes.longPressDuration.value_or(longPressDuration),
        .swipeMinDistance = changes.swipeMinDistance.value_or(swipeMinDistance),
        .swipeMaxDuration = changes.swipeMaxDuration.value_or(swipeMaxDuration),
        .mouse = changes.mouse.value_or(mouse),
    };
}

PressSeries GestureRecognizer::Settings::getPressSeries(float systemInterval) const noexcept {
    return {
        .finger = {.interval = doubleTapInterval, .distance = doubleTapDistance},
        .mouse = {.interval = doubleClickInterval > 0.0F ? doubleClickInterval : systemInterval, .distance = doubleClickDistance},
    };
}

void GestureRecognizer::Settings::validate() const {
    const std::array<std::pair<std::string_view, float>, 9> limits{{
        {"tapMaxDuration", tapMaxDuration},
        {"tapMaxMovement", tapMaxMovement},
        {"doubleTapInterval", doubleTapInterval},
        {"doubleTapDistance", doubleTapDistance},
        {"doubleClickInterval", doubleClickInterval},
        {"doubleClickDistance", doubleClickDistance},
        {"longPressDuration", longPressDuration},
        {"swipeMinDistance", swipeMinDistance},
        {"swipeMaxDuration", swipeMaxDuration},
    }};

    for (const auto& [name, limit] : limits) {
        if (!(limit >= 0.0F) || !std::isfinite(limit)) {
            throw std::invalid_argument("The gesture setting \"" + std::string(name) + "\" must be a finite number from 0.");
        }
    }
}

void GestureRecognizer::setSettings(const Settings& value) {
    value.validate();
    app = value;
}

GestureRecognizer::Settings GestureRecognizer::getSettings() const {
    Settings acting = app;
    if (followed != nullptr) {
        followed->forEachSettings([&acting](const input::Settings& added) { acting = acting.with(added.gestures); });
    }

    return acting;
}

void GestureRecognizer::update(const Input& input, float deltaSeconds, float systemInterval) {
    gestures.clear();
    settings = getSettings();
    const PressSeries series = settings.getPressSeries(systemInterval);
    time += deltaSeconds;

    // Long presses fire while the pointer is still down, so a menu can open under the finger.
    // clang-format off
    const auto pressLong = [this](Pointer& pointer) {
        if (!pointer.longPressed && !pointer.travelled && pointer.duration >= settings.longPressDuration) {
            pointer.longPressed = true;
            gestures.push_back({.type = Gesture::kLongPress, .position = pointer.position});
        }
    };
    // clang-format on

    // A finger can land and lift within one frame, so a new pointer always starts from where the touch began. Touches keep the order they began in, so an id the platform reuses within one frame ends its old pointer before the new one starts.
    for (const Touch& touch : input.getTouches()) {
        Pointer& pointer = pointers.try_emplace(touch.id, Pointer{.start = touch.startPosition}).first->second;
        moveTo(pointer, touch.position);
        pointer.duration = touch.duration;
        if (touch.isActive()) {
            pressLong(pointer);
            continue;
        }

        // A cancelled touch was taken away from the app, so it never ends as a tap or a swipe.
        if (touch.phase == TouchPhase::Ended) {
            finish(pointer, series.finger);
        }

        pointers.erase(touch.id);
    }

    if (settings.mouse && input.getTouches().empty()) {
        if (input.isMousePressed(MouseButton::Left)) {
            mouse = Pointer{.start = input.getMousePosition(), .position = input.getMousePosition(), .duration = 0.0F, .longPressed = false};
        } else if (mouse) {
            moveTo(*mouse, input.getMousePosition());
            mouse->duration += deltaSeconds;
        }
    }

    if (mouse) {
        if (input.isMouseReleased(MouseButton::Left)) {
            finish(*mouse, series.mouse);
            mouse.reset();
        } else {
            pressLong(*mouse);
        }
    }

    recognizePinch(input);
}

void GestureRecognizer::cancel() noexcept {
    pointers.clear();
    mouse.reset();
    pinch.reset();
}

// A pointer that once went farther than a tap moves stays a drag, even when it comes back to where it began.
void GestureRecognizer::moveTo(Pointer& pointer, math::Vec2 position) const noexcept {
    pointer.position = position;
    pointer.travelled = pointer.travelled || math::Vec2::distance(pointer.start, position) > settings.tapMaxMovement;
}

void GestureRecognizer::finish(const Pointer& pointer, const PressSeries::Limits& limits) {
    if (pointer.shared) {
        return;
    }

    const math::Vec2 delta = pointer.position - pointer.start;
    const float moved = delta.getLength();
    if (!pointer.longPressed && !pointer.travelled && pointer.duration <= settings.tapMaxDuration) {
        gestures.push_back({.type = Gesture::kTap, .position = pointer.position});
        const bool twice = lastTap && limits.joins(time - lastTap->first, pointer.position - lastTap->second);
        if (twice) {
            gestures.push_back({.type = Gesture::kDoubleTap, .position = pointer.position});
            lastTap.reset();
        } else {
            lastTap = std::pair{time, pointer.position};
        }

        return;
    }

    if (moved >= settings.swipeMinDistance && pointer.duration <= settings.swipeMaxDuration) {
        gestures.push_back({.type = Gesture::kSwipe, .position = pointer.position, .delta = delta});
    }
}

// The list of the fingers down keeps its memory from frame to frame.
void GestureRecognizer::recognizePinch(const Input& input) {
    fingers.clear();
    for (const Touch& touch : input.getTouches()) {
        if (touch.isActive()) {
            fingers.push_back(&touch);
        }
    }

    // Fingers that ever shared the screen belong to that gesture and never end as taps or swipes.
    if (fingers.size() > 1) {
        for (const Touch* finger : fingers) {
            pointers[finger->id].shared = true;
        }
    }

    if (fingers.size() != 2) {
        pinch.reset();
        return;
    }

    // The finger that touched first leads, so the angle of the pinch never flips with the order the platform lists the touches in.
    const Touch& lead = fingers[0]->id < fingers[1]->id ? *fingers[0] : *fingers[1];
    const Touch& other = &lead == fingers[0] ? *fingers[1] : *fingers[0];
    const math::Vec2 between = other.position - lead.position;
    const float spread = between.getLength();
    const float angle = between.getAngle();
    const math::Vec2 center = (lead.position + other.position) * 0.5F;
    const bool apart = spread >= kLeastSpread;

    // A finger that lands in the frame in which another one lifts starts a pinch of its own.
    if (lead.phase == TouchPhase::Began || other.phase == TouchPhase::Began) {
        pinch.reset();
    }

    if (!pinch) {
        if (!apart) {
            return;
        }

        pinch = Pinch{.spread = spread, .angle = angle, .center = center};
    }

    // Fingers that come too close go on moving the center, and the scale and the rotation wait until they part again.
    if (apart) {
        pinch->scale = spread / pinch->spread;
        pinch->rotation = std::remainder(angle - pinch->angle, 2.0F * std::numbers::pi_v<float>);
    }

    if (lead.phase == TouchPhase::Moved || other.phase == TouchPhase::Moved) {
        gestures.push_back({.type = Gesture::kPinch, .position = center, .delta = center - pinch->center, .scale = pinch->scale, .rotation = pinch->rotation});
    }
}

} // namespace haylen::input
