#include "platform/windows/WindowsSettings.hpp"

#include <windows.h>

#include <cstdint>
#include <optional>

#include "haylen/math/Color.hpp"
#include "haylen/platform/TextCurve.hpp"

namespace haylen::platform {

// Windows versions without the setting show light apps.
Theme WindowsSettings::readTheme() {
    return readUserNumber(kPersonalizeKey, L"AppsUseLightTheme", 1) == 0 ? Theme::Dark : Theme::Light;
}

// The text size of the accessibility settings is a percentage from 100 to 225, which Windows applies to text of every size alike, and turning off the animations of Windows clears the client area animations. A contrast theme turns on the high contrast and forces its colors.
AccessibilitySettings WindowsSettings::readAccessibility() {
    HIGHCONTRASTW contrast{.cbSize = static_cast<UINT>(sizeof(HIGHCONTRASTW)), .dwFlags = 0, .lpszDefaultScheme = nullptr};
    const bool highContrast = SystemParametersInfoW(SPI_GETHIGHCONTRAST, sizeof(contrast), &contrast, 0) != FALSE && (contrast.dwFlags & HCF_HIGHCONTRASTON) != 0;
    BOOL animations = TRUE;
    SystemParametersInfoW(SPI_GETCLIENTAREAANIMATION, 0, &animations, 0);
    BOOL screenReader = FALSE;
    SystemParametersInfoW(SPI_GETSCREENREADER, 0, &screenReader, 0);
    const TextCurve textCurve = TextCurve::uniform(static_cast<float>(readUserNumber(kAccessibilityKey, L"TextScaleFactor", 100)) / 100.0F);
    return {
        .textScale = textCurve.getFactor(),
        .textCurve = textCurve,
        .reducedMotion = animations == FALSE,
        .highContrast = highContrast,
        .reducedTransparency = readUserNumber(kPersonalizeKey, L"EnableTransparency", 1) == 0,
        .screenReader = screenReader != FALSE,
        .forcedColors = highContrast ? std::optional(readSystemColors()) : std::nullopt,
    };
}

// The system colors are those of the contrast theme while one is on, where `GetSysColor` answers each one as red, green and blue in its lowest bytes.
SystemColors WindowsSettings::readSystemColors() {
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

int WindowsSettings::getSystemColorIndex(SystemColors::Role role) noexcept {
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

std::uint32_t WindowsSettings::readUserNumber(const wchar_t* key, const wchar_t* name, std::uint32_t missing) {
    DWORD value = 0;
    DWORD size = sizeof(value);
    return RegGetValueW(HKEY_CURRENT_USER, key, name, RRF_RT_REG_DWORD, nullptr, &value, &size) == ERROR_SUCCESS ? value : missing;
}

} // namespace haylen::platform
