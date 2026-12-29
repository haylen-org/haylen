#pragma once

#include <span>

#include "haylen/platform/AccessibilitySettings.hpp"

namespace haylen::platform::android {

// Reads the accessibility settings that the `HaylenAccessibility` class of the Android library reports. It compiles on every platform, so the tests of every host check it.
class Accessibility final {
  public:
    // Takes the size in density-independent pixels that text of each size of `TextCurve::kSampleSizes` in scaled pixels takes, which every family of text follows, since Android scales text by its size alone. Throws `std::invalid_argument` when the sizes are not one for each sample, which a library of another version of the engine reports.
    [[nodiscard]] static AccessibilitySettings toSettings(std::span<const float> textSizes, bool reducedMotion, bool highContrast, bool screenReader, float doubleTapInterval, float longPressDuration);
};

} // namespace haylen::platform::android
