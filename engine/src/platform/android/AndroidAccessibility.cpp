#include "platform/android/AndroidAccessibility.hpp"

#include <cstddef>
#include <format>
#include <stdexcept>

#include "haylen/platform/TextCurve.hpp"

namespace haylen::platform {

// Android has no setting for reduced transparency.
AccessibilitySettings AndroidAccessibility::toSettings(std::span<const float> textSizes, bool reducedMotion, bool highContrast, bool screenReader) {
    if (textSizes.size() != TextCurve::kSampleSizes.size()) {
        throw std::invalid_argument(std::format("The Android library reported the size of text at {} sizes, where the engine reads {}. Build the engine SDK again with \"haylen sdk build --target android\".", textSizes.size(), TextCurve::kSampleSizes.size()));
    }

    TextCurve curve;
    for (const auto& entry : TextCurve::kFamilyNames) {
        const TextCurve::Family family = entry.second;
        for (std::size_t sample = 0; sample < textSizes.size(); ++sample) {
            curve.setSize(family, sample, textSizes[sample]);
        }
    }

    return {.textScale = curve.getFactor(), .textCurve = curve, .reducedMotion = reducedMotion, .highContrast = highContrast, .reducedTransparency = false, .screenReader = screenReader};
}

} // namespace haylen::platform
