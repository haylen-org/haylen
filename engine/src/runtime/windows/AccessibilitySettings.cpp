#include "runtime/windows/AccessibilitySettings.hpp"

#include <cstdint>
#include <optional>

#include "haylen/math/Color.hpp"
#include "haylen/platform/TextCurve.hpp"
#include "runtime/Process.hpp"
#include "runtime/windows/Settings.hpp"

namespace haylen::platform::windows {

void AccessibilitySettings::observe() {
    messages->add(*this);
    Process::getCurrent().getSystemState().reportAccessibilitySettings(read());
}

void AccessibilitySettings::stop() {
    messages->remove(*this);
}

// The text size of the accessibility settings is a percentage from 100 to 225, which Windows applies to text of every size alike, and turning off the animations of Windows clears the client area animations. A contrast theme turns on the high contrast and forces its colors.
platform::AccessibilitySettings AccessibilitySettings::read() {
    HIGHCONTRASTW contrast{.cbSize = static_cast<UINT>(sizeof(HIGHCONTRASTW)), .dwFlags = 0, .lpszDefaultScheme = nullptr};
    const bool highContrast = SystemParametersInfoW(SPI_GETHIGHCONTRAST, sizeof(contrast), &contrast, 0) != FALSE && (contrast.dwFlags & HCF_HIGHCONTRASTON) != 0;
    BOOL animations = TRUE;
    SystemParametersInfoW(SPI_GETCLIENTAREAANIMATION, 0, &animations, 0);
    BOOL screenReader = FALSE;
    SystemParametersInfoW(SPI_GETSCREENREADER, 0, &screenReader, 0);
    const TextCurve textCurve = TextCurve::uniform(static_cast<float>(Settings::readUserNumber(Settings::kAccessibilityKey, L"TextScaleFactor", 100)) / 100.0F);
    return {
        .textScale = textCurve.getFactor(),
        .textCurve = textCurve,
        .reducedMotion = animations == FALSE,
        .highContrast = highContrast,
        .reducedTransparency = Settings::readUserNumber(Settings::kPersonalizeKey, L"EnableTransparency", 1) == 0,
        .screenReader = screenReader != FALSE,
        .forcedColors = highContrast ? std::optional(readSystemColors()) : std::nullopt,
        .doubleClickInterval = static_cast<float>(GetDoubleClickTime()) / 1000.0F,
    };
}

// The system colors are those of the contrast theme while one is on, where `GetSysColor` answers each one as red, green and blue in its lowest bytes.
SystemColors AccessibilitySettings::readSystemColors() {
    SystemColors colors;
    for (const auto& entry : core::EnumNames<SystemColors::Role>::kNames) {
        const DWORD color = GetSysColor(getSystemColorIndex(entry.second));
        const auto red = static_cast<std::uint8_t>(color & 0xFFU);
        const auto green = static_cast<std::uint8_t>((color >> 8U) & 0xFFU);
        const auto blue = static_cast<std::uint8_t>((color >> 16U) & 0xFFU);
        colors.set(entry.second, math::Color::fromRgba8(red, green, blue));
    }

    return colors;
}

int AccessibilitySettings::getSystemColorIndex(SystemColors::Role role) noexcept {
    switch (role) {
    case SystemColors::Role::Canvas:
        return COLOR_WINDOW;
    case SystemColors::Role::CanvasText:
        return COLOR_WINDOWTEXT;
    case SystemColors::Role::LinkText:
        return COLOR_HOTLIGHT;
    case SystemColors::Role::GrayText:
        return COLOR_GRAYTEXT;
    case SystemColors::Role::Highlight:
        return COLOR_HIGHLIGHT;
    case SystemColors::Role::HighlightText:
        return COLOR_HIGHLIGHTTEXT;
    case SystemColors::Role::ButtonFace:
        return COLOR_BTNFACE;
    case SystemColors::Role::ButtonText:
        return COLOR_BTNTEXT;
    }

    return COLOR_WINDOW;
}

// The colors that a contrast theme forces change with the system colors, which a person may edit while the theme stays on.
void AccessibilitySettings::receive(UINT message, WPARAM, LPARAM) {
    if (message == WM_SETTINGCHANGE || message == WM_SYSCOLORCHANGE) {
        Process::getCurrent().getSystemState().reportAccessibilitySettings(read());
    }
}

} // namespace haylen::platform::windows
