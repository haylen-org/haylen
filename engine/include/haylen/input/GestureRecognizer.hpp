#pragma once

#include <cstdint>
#include <map>
#include <optional>
#include <span>
#include <string_view>
#include <utility>
#include <vector>

#include "haylen/input/Gesture.hpp"
#include "haylen/input/PinchMotion.hpp"
#include "haylen/input/PressSeries.hpp"
#include "haylen/input/Settings.hpp"
#include "haylen/input/Touch.hpp"
#include "haylen/math/Vec2.hpp"

namespace haylen::input {

class Input;

// Turns touches, and the left mouse button when no finger is down, into taps, double taps, long presses, swipes and pinches, once per frame.
class GestureRecognizer final {
  public:
    static constexpr std::string_view kService = "haylen.input.GestureRecognizer";

    // Distances are in design units and times in seconds. A double click interval of 0 takes the one that the person set in the system.
    struct Settings {
        float tapMaxDuration = 0.3F;
        float tapMaxMovement = 24.0F;
        float doubleTapInterval = PressSeries::kFinger.interval;
        float doubleTapDistance = PressSeries::kFinger.distance;
        float doubleClickInterval = 0.0F;
        float doubleClickDistance = PressSeries::kMouse.distance;
        float longPressDuration = 0.5F;
        float swipeMinDistance = 90.0F;
        float swipeMaxDuration = 0.5F;
        bool mouse = true;

        // Returns these settings with the ones that the changes name in their place.
        [[nodiscard]] Settings with(const input::Settings::Gestures& changes) const noexcept;

        // Returns the limits of the series of presses, with the double click interval of the system where these settings name none.
        [[nodiscard]] PressSeries getPressSeries(float systemInterval) const noexcept;

        // Throws `std::invalid_argument` for a distance or a time that is negative or not finite.
        void validate() const;
    };

    // Throws `std::invalid_argument` for settings that `Settings::validate` refuses, as `setSettings` does.
    explicit GestureRecognizer(const Settings& value = kDefaultSettings);

    // Takes the input whose added settings lie over those of the app, which outlives the recognizer. Without one only the settings of the app act.
    void follow(const Input& input) noexcept {
        followed = &input;
    }

    // Recognizes the gestures of a frame, whose clicks of the mouse pair within the double click interval of the system unless the settings name one.
    void update(const Input& input, float systemInterval = PressSeries::kMouse.interval);

    // Drops every finger, the mouse press and the pinch in progress without recognizing them, which the engine does together with `Input::releaseAll` when the app loses focus or leaves the foreground.
    void cancel() noexcept;

    [[nodiscard]] std::span<const Gesture> getGestures() const noexcept {
        return gestures;
    }

    // The settings that act now: those of the app with the ones that owners added to the input over them.
    [[nodiscard]] Settings getSettings() const;

    // The settings of the app, which `setSettings` sets and which act where no owner changes them.
    [[nodiscard]] const Settings& getAppSettings() const noexcept {
        return app;
    }
    void setSettings(const Settings& value);

  private:
    struct Pointer {
        math::Vec2 start;
        math::Vec2 position{};
        float duration = 0.0F;
        bool longPressed = false;
        bool shared = false;
        bool travelled = false;
    };

    // A tap at the moment that the system took its end, in seconds, by a finger or by the mouse.
    struct Tap {
        double time = 0.0;
        math::Vec2 position;
        bool finger = true;
    };

    static const Settings kDefaultSettings;

    void finish(const Pointer& pointer, const Tap& tap, const PressSeries::Limits& limits);
    void recognizePinch(const Input& input);

    const Input* followed = nullptr;
    Settings app;

    // The settings that the last update recognized with.
    Settings settings;
    std::vector<Gesture> gestures;
    std::map<std::uint64_t, Pointer> pointers;
    std::optional<Pointer> mouse;
    std::optional<Tap> lastTap;
    std::optional<PinchMotion> pinch;
    std::vector<const Touch*> fingers;
};

} // namespace haylen::input
