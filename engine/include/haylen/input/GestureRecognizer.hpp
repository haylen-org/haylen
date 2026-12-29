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
#include "haylen/input/PressTimes.hpp"
#include "haylen/input/Settings.hpp"
#include "haylen/input/Touch.hpp"
#include "haylen/math/Vec2.hpp"

namespace haylen::input {

class Input;

// Turns touches, and the left mouse button when no finger is down, into taps, double taps, long presses, swipes and pinches, once per frame.
class GestureRecognizer final {
  public:
    static constexpr std::string_view kService = "haylen.input.GestureRecognizer";

    // Distances are in design units and times in seconds. The `doubleTapInterval`, the `doubleClickInterval` and the `longPressDuration` are those of the system while they are empty.
    struct Settings {
        float tapMaxDuration = 0.3F;
        float tapMaxMovement = 24.0F;
        std::optional<float> doubleTapInterval{};
        float doubleTapDistance = PressSeries::kFinger.distance;
        std::optional<float> doubleClickInterval{};
        float doubleClickDistance = PressSeries::kMouse.distance;
        std::optional<float> longPressDuration{};
        float swipeMinDistance = 90.0F;
        float swipeMaxDuration = 0.5F;
        bool mouse = true;

        // Returns these settings with the ones that the changes name in their place.
        [[nodiscard]] Settings with(const input::Settings::Gestures& changes) const noexcept;

        // Returns these settings with the times of the system in the place of those that they leave to it.
        [[nodiscard]] Settings resolve(const PressTimes& times) const noexcept;

        // The limits of the series of presses, with the times that act where no system tells its own in the place of the empty ones.
        [[nodiscard]] PressSeries getPressSeries() const noexcept;

        // Throws `std::invalid_argument` for a distance or a time that is negative or not finite.
        void validate() const;
    };

    // Throws `std::invalid_argument` for settings that `Settings::validate` refuses, as `setSettings` does.
    explicit GestureRecognizer(const Settings& value = kDefaultSettings);

    // Takes the input whose added settings lie over those of the app, which outlives the recognizer. Without one only the settings of the app act.
    void follow(const Input& input) noexcept {
        followed = &input;
    }

    // Takes the times of the system, which act where the settings name none.
    void setPressTimes(const PressTimes& value) noexcept {
        pressTimes = value;
    }

    // Recognizes the gestures of a frame.
    void update(const Input& input);

    // Drops every finger, the mouse press and the pinch in progress without recognizing them, which the engine does together with `Input::releaseAll` when the app loses focus or leaves the foreground.
    void cancel() noexcept;

    [[nodiscard]] std::span<const Gesture> getGestures() const noexcept {
        return gestures;
    }

    // The settings that act now: those of the app with the ones that owners added to the input over them, and the times of the system where they name none, so none of them is empty.
    [[nodiscard]] Settings getSettings() const;

    // The settings that act in an app, which are the defaults with the times of the system when no recognizer runs.
    [[nodiscard]] static Settings getActing(const GestureRecognizer* recognizer, const PressTimes& times) noexcept;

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
    PressTimes pressTimes;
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
