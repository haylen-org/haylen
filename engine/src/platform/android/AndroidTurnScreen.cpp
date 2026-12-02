#include "platform/android/AndroidTurnScreen.hpp"

#include <algorithm>
#include <cmath>

#include "platform/android/AndroidActivity.hpp"
#include "platform/android/JavaBridge.hpp"

namespace haylen::platform {

bool AndroidTurnScreen::isWindowShapeFree() {
    return AndroidActivity::isWindowShapeFree();
}

bool AndroidTurnScreen::isWindowFillingScreen() {
    return AndroidActivity::isWindowFillingScreen();
}

// The text takes black or white, whichever reads better on each background, and the dark mode keeps the light background without a dark one of its own.
void AndroidTurnScreen::show(const Request& value) {
    const math::Color dark = value.darkBackground.value_or(value.background);
    const std::array<std::int32_t, 4> colors{toArgb(value.background), toArgb(value.background.getContrastingColor()), toArgb(dark), toArgb(dark.getContrastingColor())};
    JavaBridge::showTurnScreen(value.orientation == Orientation::Portrait ? 1 : 0, colors);
}

void AndroidTurnScreen::hide() {
    JavaBridge::hideTurnScreen();
}

std::int32_t AndroidTurnScreen::toArgb(const math::Color& value) noexcept {
    const auto channel = [](float component) { return static_cast<std::uint32_t>(std::lround(std::clamp(component, 0.0F, 1.0F) * 255.0F)); };
    const std::uint32_t argb = (0xFFU << 24U) | (channel(value.r) << 16U) | (channel(value.g) << 8U) | channel(value.b);
    return static_cast<std::int32_t>(argb);
}

} // namespace haylen::platform
