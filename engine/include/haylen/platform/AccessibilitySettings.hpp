#pragma once

#include <optional>

#include "haylen/input/PressSeries.hpp"
#include "haylen/input/PressTimes.hpp"
#include "haylen/platform/SystemColors.hpp"
#include "haylen/platform/TextCurve.hpp"

namespace haylen::platform {

// The accessibility settings of the system as the platform last reported them, which the user may change while the app runs. A platform that has no such setting reports its default.
struct AccessibilitySettings {
    // How much larger the system draws body text than its normal size, where 1 is the normal size, which every platform reports as the factor of the text curve.
    float textScale = 1.0F;

    // How large the system draws text of each size and family. A platform that grows text of every size alike reports the uniform curve of the text scale.
    TextCurve textCurve{};
    bool reducedMotion = false;
    bool highContrast = false;
    bool reducedTransparency = false;

    // Whether a screen reader runs, which reads the interface aloud and moves through it by its own gestures.
    bool screenReader = false;

    // The colors the system forces on every app while forced colors are on, such as a contrast theme of Windows or the forced colors of a browser, and nothing while they are off.
    std::optional<SystemColors> forcedColors{};

    // The longest time between the two clicks of a double click of the mouse, in seconds, which the person sets on Windows and macOS.
    float doubleClickInterval = input::PressSeries::kMouse.interval;

    // The longest time between the two taps of a double tap, and how long a finger rests for a long press, in seconds, which the person sets on Android.
    float doubleTapInterval = input::PressSeries::kFinger.interval;
    float longPressDuration = input::PressTimes::kLongPress;

    [[nodiscard]] input::PressTimes getPressTimes() const noexcept {
        return {.doubleClickInterval = doubleClickInterval, .doubleTapInterval = doubleTapInterval, .longPressDuration = longPressDuration};
    }

    [[nodiscard]] bool operator==(const AccessibilitySettings&) const = default;
};

} // namespace haylen::platform
