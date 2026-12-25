#pragma once

#include <cstdint>
#include <map>
#include <optional>
#include <span>
#include <string_view>
#include <utility>
#include <vector>

#include "haylen/input/Gesture.hpp"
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
    void update(const Input& input, float deltaSeconds, float systemInterval = PressSeries::kMouse.interval);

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
    // The least design units between two fingers that spread and turn. Closer ones, such as those that meet in one point, have no spread to divide by and no direction to turn from.
    static constexpr float kLeastSpread = 8.0F;

    // Where the two fingers of a pinch began, how far apart, at which angle from the first finger to the second and around which center, and the scale and the rotation that they reached.
    struct Pinch {
        float spread = 0.0F;
        float angle = 0.0F;
        math::Vec2 center{};
        float scale = 1.0F;
        float rotation = 0.0F;
    };

    struct Pointer {
        math::Vec2 start;
        math::Vec2 position{};
        float duration = 0.0F;
        bool longPressed = false;
        bool shared = false;
        bool travelled = false;
    };

    static const Settings kDefaultSettings;

    void moveTo(Pointer& pointer, math::Vec2 position) const noexcept;
    void finish(const Pointer& pointer, const PressSeries::Limits& limits);
    void recognizePinch(const Input& input);

    const Input* followed = nullptr;
    Settings app;

    // The settings that the last update recognized with.
    Settings settings;
    std::vector<Gesture> gestures;
    std::map<std::uint64_t, Pointer> pointers;
    std::optional<Pointer> mouse;
    std::optional<std::pair<double, math::Vec2>> lastTap;
    std::optional<Pinch> pinch;
    std::vector<const Touch*> fingers;
    double time = 0.0;
};

} // namespace haylen::input
