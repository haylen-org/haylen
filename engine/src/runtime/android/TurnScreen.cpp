#include "runtime/android/TurnScreen.hpp"

#include <algorithm>
#include <cmath>
#include <utility>

namespace haylen::platform::android {

TurnScreen::TurnScreen(std::shared_ptr<Jni> value, std::shared_ptr<const Activity> reporter) : jni(std::move(value)), activity(std::move(reporter)) {
    const jclass turnScreen = jni->findClass("dev/haylen/HaylenTurnScreen");
    showMethod = jni->findMethod(turnScreen, "show", "(IIIII)V");
    hideMethod = jni->findMethod(turnScreen, "hide", "()V");
}

bool TurnScreen::isWindowShapeFree() noexcept {
    return activity->isWindowShapeFree();
}

bool TurnScreen::isWindowFillingScreen() noexcept {
    return activity->isWindowFillingScreen();
}

// The text takes black or white, whichever reads better on each background.
void TurnScreen::show(const TurnScreenClient::Request& value) {
    const math::Color& dark = value.darkBackground;
    const jint orientation = value.orientation == DeviceScreenClient::Orientation::Portrait ? 1 : 0;
    jni->call(showMethod, {{.i = orientation}, {.i = toArgb(value.background)}, {.i = toArgb(value.background.getContrastingColor())}, {.i = toArgb(dark)}, {.i = toArgb(dark.getContrastingColor())}});
}

void TurnScreen::hide() noexcept {
    jni->call(hideMethod);
}

std::int32_t TurnScreen::toArgb(const math::Color& value) noexcept {
    const auto channel = [](float component) { return static_cast<std::uint32_t>(std::lround(std::clamp(component, 0.0F, 1.0F) * 255.0F)); };
    const std::uint32_t argb = (0xFFU << 24U) | (channel(value.r) << 16U) | (channel(value.g) << 8U) | channel(value.b);
    return static_cast<std::int32_t>(argb);
}

} // namespace haylen::platform::android
