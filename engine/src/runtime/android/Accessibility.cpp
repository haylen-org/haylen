#include "runtime/android/Accessibility.hpp"

#include <cstddef>
#include <format>
#include <stdexcept>

#include "haylen/platform/TextCurve.hpp"
#include "platform/SystemValue.hpp"

namespace haylen::platform::android {

// Android has no setting for reduced transparency.
AccessibilitySettings Accessibility::toSettings(std::span<const float> textSizes, bool reducedMotion, bool highContrast, bool screenReader, float doubleTapInterval, float longPressDuration) {
    if (textSizes.size() != TextCurve::kSampleSizes.size()) {
        throw std::invalid_argument(std::format("The Android library reported the size of text at {} sizes, where the engine reads {}. Build the engine SDK again with \"haylen sdk build --target android\".", textSizes.size(), TextCurve::kSampleSizes.size()));
    }

    TextCurve curve;
    for (const TextCurve::Family family : core::EnumNames<TextCurve::Family>::values()) {
        for (std::size_t sample = 0; sample < textSizes.size(); ++sample) {
            curve.setSize(family, sample, textSizes[sample]);
        }
    }

    AccessibilitySettings settings{.textScale = curve.getFactor(), .textCurve = curve, .reducedMotion = reducedMotion, .highContrast = highContrast, .reducedTransparency = false, .screenReader = screenReader};
    if (const float interval = SystemValue::check(SystemValue::kDoubleTapInterval, doubleTapInterval); interval > 0.0F) {
        settings.doubleTapInterval = interval;
    }

    if (const float duration = SystemValue::check(SystemValue::kLongPressDuration, longPressDuration); duration > 0.0F) {
        settings.longPressDuration = duration;
    }

    return settings;
}

} // namespace haylen::platform::android
