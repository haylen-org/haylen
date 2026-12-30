#include "haylen/input/GestureRecognizer.hpp"

#include <array>
#include <cmath>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>

#include "haylen/input/Input.hpp"
#include "haylen/input/Settings.hpp"
#include "haylen/platform/InputClock.hpp"

namespace haylen::input {

const GestureRecognizer::Settings GestureRecognizer::kDefaultSettings{};

GestureRecognizer::GestureRecognizer(const Settings& value) : app(value), settings(value) {
    app.validate();
    gestures.reserve(Gesture::kFrameRoom);
}

GestureRecognizer::Settings GestureRecognizer::Settings::with(const input::Settings::Gestures& changes) const noexcept {
    return {
        .tapMaxDuration = changes.tapMaxDuration.value_or(tapMaxDuration),
        .tapMaxMovement = changes.tapMaxMovement.value_or(tapMaxMovement),
        .doubleTapInterval = changes.doubleTapInterval ? changes.doubleTapInterval : doubleTapInterval,
        .doubleTapDistance = changes.doubleTapDistance.value_or(doubleTapDistance),
        .doubleClickInterval = changes.doubleClickInterval ? changes.doubleClickInterval : doubleClickInterval,
        .doubleClickDistance = changes.doubleClickDistance.value_or(doubleClickDistance),
        .longPressDuration = changes.longPressDuration ? changes.longPressDuration : longPressDuration,
        .swipeMinDistance = changes.swipeMinDistance.value_or(swipeMinDistance),
        .swipeMaxDuration = changes.swipeMaxDuration.value_or(swipeMaxDuration),
        .mouse = changes.mouse.value_or(mouse),
    };
}

GestureRecognizer::Settings GestureRecognizer::Settings::resolve(const PressTimes& times) const noexcept {
    Settings resolved = *this;
    resolved.doubleTapInterval = doubleTapInterval.value_or(times.doubleTapInterval);
    resolved.doubleClickInterval = doubleClickInterval.value_or(times.doubleClickInterval);
    resolved.longPressDuration = longPressDuration.value_or(times.longPressDuration);
    return resolved;
}

GestureRecognizer::Settings GestureRecognizer::getActing(const GestureRecognizer* recognizer, const PressTimes& times) noexcept {
    return recognizer != nullptr ? recognizer->getSettings() : Settings{}.resolve(times);
}

PressSeries GestureRecognizer::Settings::getPressSeries() const noexcept {
    return {
        .finger = {.interval = doubleTapInterval.value_or(PressSeries::kFinger.interval), .distance = doubleTapDistance},
        .mouse = {.interval = doubleClickInterval.value_or(PressSeries::kMouse.interval), .distance = doubleClickDistance},
    };
}

void GestureRecognizer::Settings::validate() const {
    const std::array<std::pair<std::string_view, float>, 9> limits{{
        {"tapMaxDuration", tapMaxDuration},
        {"tapMaxMovement", tapMaxMovement},
        {"doubleTapInterval", doubleTapInterval.value_or(0.0F)},
        {"doubleTapDistance", doubleTapDistance},
        {"doubleClickInterval", doubleClickInterval.value_or(0.0F)},
        {"doubleClickDistance", doubleClickDistance},
        {"longPressDuration", longPressDuration.value_or(0.0F)},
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

    return acting.resolve(pressTimes);
}

void GestureRecognizer::update(const Input& input) {
    gestures.clear();
    settings = getSettings();
    const PressSeries series = settings.getPressSeries();

    // Long presses fire while the pointer is still down, so a menu can open under the finger.
    // clang-format off
    const auto pressLong = [this](Pointer& pointer) {
        if (!pointer.longPressed && !pointer.travelled && pointer.duration >= settings.longPressDuration.value_or(PressTimes::kLongPress)) {
            pointer.longPressed = true;
            gestures.push_back({.type = Gesture::kLongPress, .position = pointer.position});
        }
    };
    // clang-format on

    // A finger can land and lift within one frame, so a new pointer always starts from where the touch began. Touches keep the order they began in, so an id the platform reuses within one frame ends its old pointer before the new one starts.
    // clang-format off
    const auto read = [this, &pressLong](const Touch& touch, Pointer& pointer, const PressSeries::Limits& limits, bool finger) {
        pointer.position = touch.position;
        pointer.duration = touch.duration;
        pointer.travelled = pointer.travelled || touch.travel > settings.tapMaxMovement;
        if (touch.isActive()) {
            pressLong(pointer);
            return true;
        }

        // A cancelled touch was taken away from the app, so it never ends as a tap or a swipe.
        if (touch.phase == TouchPhase::Ended) {
            finish(pointer, {.time = platform::InputClock::toSeconds(touch.time), .position = touch.position, .finger = finger}, limits);
        }

        return false;
    };
    // clang-format on
    for (const Touch& touch : input.getTouches()) {
        if (!read(touch, pointers.try_emplace(touch.id, Pointer{.start = touch.startPosition}).first->second, series.finger, true)) {
            pointers.erase(touch.id);
        }
    }

    const Touch* press = input.findMousePress();
    if (settings.mouse && input.getTouches().empty() && press != nullptr && input.isMousePressed(MouseButton::Left)) {
        mouse = Pointer{.start = press->startPosition};
    }

    if (mouse && (press == nullptr || !read(*press, *mouse, series.mouse, false))) {
        mouse.reset();
    }

    recognizePinch(input);
}

void GestureRecognizer::cancel() noexcept {
    pointers.clear();
    mouse.reset();
    pinch.reset();
}

// The taps of a finger and the clicks of the mouse never pair with each other.
void GestureRecognizer::finish(const Pointer& pointer, const Tap& tap, const PressSeries::Limits& limits) {
    if (pointer.shared) {
        return;
    }

    const math::Vec2 delta = pointer.position - pointer.start;
    const float moved = delta.getLength();
    if (!pointer.longPressed && !pointer.travelled && pointer.duration <= settings.tapMaxDuration) {
        gestures.push_back({.type = Gesture::kTap, .position = pointer.position});
        const bool twice = lastTap && lastTap->finger == tap.finger && limits.joins(tap.time - lastTap->time, tap.position - lastTap->position);
        if (twice) {
            gestures.push_back({.type = Gesture::kDoubleTap, .position = pointer.position});
            lastTap.reset();
        } else {
            lastTap = tap;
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

    // A finger that lands in the frame in which another one lifts starts a pinch of its own.
    if (!pinch || lead.phase == TouchPhase::Began || other.phase == TouchPhase::Began) {
        pinch.emplace();
    }

    const bool began = pinch->move(lead.position, other.position);
    if (began && (lead.phase == TouchPhase::Moved || other.phase == TouchPhase::Moved)) {
        gestures.push_back({.type = Gesture::kPinch, .position = pinch->getCenter(), .delta = pinch->getTravel(), .scale = pinch->getScale(), .rotation = pinch->getRotation()});
    }
}

} // namespace haylen::input
