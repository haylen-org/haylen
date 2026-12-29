#include <gtest/gtest.h>

#include <array>
#include <cstddef>
#include <stdexcept>

#include "haylen/platform/TextCurve.hpp"
#include "runtime/android/Accessibility.hpp"

namespace haylen::platform::android {

// Android 14 grows small text by the whole font scale and large text less, which every family of text follows.
TEST(AndroidAccessibilityTest, ReadsTheTextSizesOfTheFontScale) {
    std::array<float, TextCurve::kSampleSizes.size()> sizes{};
    for (std::size_t sample = 0; sample < sizes.size(); ++sample) {
        sizes[sample] = TextCurve::kSampleSizes[sample] < 20.0F ? TextCurve::kSampleSizes[sample] * 2.0F : TextCurve::kSampleSizes[sample] + 20.0F;
    }

    const AccessibilitySettings settings = Accessibility::toSettings(sizes, true, false, true, 0.3F, 0.4F);
    EXPECT_FLOAT_EQ(settings.textScale, 2.0F);
    EXPECT_FLOAT_EQ(settings.textCurve.apply(TextCurve::Family::Display, 48.0F), 68.0F);
    EXPECT_FLOAT_EQ(settings.textCurve.apply(TextCurve::Family::Caption, 12.0F), 24.0F);
    EXPECT_TRUE(settings.reducedMotion);
    EXPECT_FALSE(settings.highContrast);
    EXPECT_FALSE(settings.reducedTransparency);
    EXPECT_TRUE(settings.screenReader);
    EXPECT_FALSE(settings.forcedColors.has_value());
    EXPECT_FLOAT_EQ(settings.doubleTapInterval, 0.3F);
    EXPECT_FLOAT_EQ(settings.longPressDuration, 0.4F);

    // A time that no person works with keeps the one of the engine.
    const AccessibilitySettings absurd = Accessibility::toSettings(sizes, true, false, true, 0.0F, 3600.0F);
    EXPECT_FLOAT_EQ(absurd.doubleTapInterval, AccessibilitySettings{}.doubleTapInterval);
    EXPECT_FLOAT_EQ(absurd.longPressDuration, AccessibilitySettings{}.longPressDuration);
}

TEST(AndroidAccessibilityTest, RefusesTextSizesOfOtherSamples) {
    const std::array<float, 3> sizes{8.0F, 10.0F, 12.0F};
    EXPECT_THROW(static_cast<void>(Accessibility::toSettings(sizes, false, false, false, 0.3F, 0.4F)), std::invalid_argument);
}

} // namespace haylen::platform::android
