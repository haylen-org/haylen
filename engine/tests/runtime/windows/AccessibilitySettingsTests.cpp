#include <gtest/gtest.h>

#include <windows.h>

#include <cstdint>

#include "haylen/math/Color.hpp"
#include "haylen/platform/SystemColors.hpp"
#include "haylen/platform/TextCurve.hpp"

#include "runtime/windows/AccessibilitySettings.hpp"

namespace haylen::platform::windows {

// The settings of the user who runs the tests are whatever they are, so the test checks that the reader turns them into values the engine accepts and agrees with what Windows answers directly.
TEST(WindowsAccessibilitySettingsTest, ReadsTheAccessibilitySettingsOfTheUser) {
    const platform::AccessibilitySettings settings = AccessibilitySettings::read();
    EXPECT_GE(settings.textScale, 1.0F);
    EXPECT_LE(settings.textScale, 2.25F);

    BOOL animations = TRUE;
    ASSERT_NE(SystemParametersInfoW(SPI_GETCLIENTAREAANIMATION, 0, &animations, 0), FALSE);
    EXPECT_EQ(settings.reducedMotion, animations == FALSE);
    HIGHCONTRASTW contrast{.cbSize = static_cast<UINT>(sizeof(HIGHCONTRASTW)), .dwFlags = 0, .lpszDefaultScheme = nullptr};
    ASSERT_NE(SystemParametersInfoW(SPI_GETHIGHCONTRAST, sizeof(contrast), &contrast, 0), FALSE);
    EXPECT_EQ(settings.highContrast, (contrast.dwFlags & HCF_HIGHCONTRASTON) != 0);

    EXPECT_FLOAT_EQ(settings.doubleClickInterval, static_cast<float>(GetDoubleClickTime()) / 1000.0F);

    // Windows grows text of every size by its text size, and a contrast theme forces the system colors.
    EXPECT_EQ(settings.textCurve, TextCurve::uniform(settings.textScale));
    ASSERT_EQ(settings.forcedColors.has_value(), settings.highContrast);
    if (settings.forcedColors) {
        const DWORD canvas = GetSysColor(COLOR_WINDOW);
        EXPECT_EQ(settings.forcedColors->get(SystemColors::Role::Canvas), math::Color::fromRgba8(static_cast<std::uint8_t>(canvas & 0xFFU), static_cast<std::uint8_t>((canvas >> 8U) & 0xFFU), static_cast<std::uint8_t>((canvas >> 16U) & 0xFFU)));
    }
}

} // namespace haylen::platform::windows
