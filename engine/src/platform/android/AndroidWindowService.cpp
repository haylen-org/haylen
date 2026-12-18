#include "platform/android/AndroidWindowService.hpp"

#include <format>
#include <functional>

#include "haylen/platform/SystemDisplaysClient.hpp"
#include "haylen/platform/Window.hpp"
#include "platform/ContractAnswers.hpp"
#include "platform/ContractWindow.hpp"
#include "platform/NativeWindow.hpp"
#include "platform/Player.hpp"
#include "platform/RuntimeServices.hpp"
#include "platform/android/AndroidActivity.hpp"
#include "platform/android/AndroidRuntime.hpp"
#include "platform/android/JavaBridge.hpp"

namespace haylen::platform {

math::Vec2 AndroidWindowService::getFramebufferSize() noexcept {
    return NativeWindow::getFramebufferSize();
}

// The activity reports the window pixels per point, the density of the display, and the window the framebuffer pixels per window pixel.
float AndroidWindowService::getDpiScale() noexcept {
    return AndroidActivity::getDensity() * NativeWindow::getScale();
}

bool AndroidWindowService::isFullscreen() noexcept {
    return true;
}

// The window of an Android app always covers the screen that shows it, in the mode that the system picks.
void AndroidWindowService::enterFullscreen(const WindowClient::FullscreenTarget& target, HaylenCallback answer) {
    const std::function<void(SystemAnswer answer)> reply = ContractAnswers::hold(answer);
    const SystemDisplaysClient displays = RuntimeServices::require<SystemDisplaysClient>(Player::getKernel());
    if (target.display != displays.getWindowDisplayId() || target.exclusive) {
        reply({.state = SystemAnswer::State::Unsupported, .message = "The window of this platform stays on the display that shows it, in the mode that the system picks."});
        return;
    }

    reply({.state = SystemAnswer::State::Granted});
}

void AndroidWindowService::leaveFullscreen(HaylenCallback answer) noexcept {
    ContractAnswers::hold(answer)({.state = SystemAnswer::State::Unsupported, .message = "An Android app always covers its screen, so it never leaves fullscreen."});
}

void AndroidWindowService::setTitle(std::string_view) noexcept {}

void AndroidWindowService::setCursor(WindowClient::Cursor) noexcept {}

void AndroidWindowService::setMouseMode(WindowClient::MouseMode mode, HaylenCallback answer) noexcept {
    const std::function<void(SystemAnswer answer)> reply = ContractAnswers::hold(answer);
    const Window::MouseMode value = ContractWindow::read(mode);
    if (value != Window::MouseMode::Normal) {
        reply({.state = SystemAnswer::State::Unsupported, .message = std::format("Android apps of the engine read the pointer as it moves on the screen, so the mouse keeps the mode \"normal\" instead of \"{}\".", Window::mouseModeName(value))});
        return;
    }

    reply({.state = SystemAnswer::State::Granted});
}

bool AndroidWindowService::canBeTransparent() noexcept {
    return false;
}

// The frame thread draws for each refresh of the display while the activity has a window.
bool AndroidWindowService::isTakingFrames() noexcept {
    return true;
}

void AndroidWindowService::requestClose() noexcept {
    AndroidRuntime::get().requestQuit();
}

void AndroidWindowService::close() noexcept {
    AndroidRuntime::get().quit();
}

// A quit finishes the activity like the back button does.
bool AndroidWindowService::canQuit() noexcept {
    return true;
}

void AndroidWindowService::endSplashScreen(float fadeOutSeconds) noexcept {
    AndroidActivity::endSplashScreen(fadeOutSeconds);
}

// The UI thread hands the frame thread its lifecycle and input through a queue that waits for the halt to end, and only the end of the window or the activity holds the UI thread until the frame thread handles it.
bool AndroidWindowService::pumpHaltedEvents() noexcept {
    return AndroidRuntime::get().isEnding();
}

// The activity decides where the focus goes.
void AndroidWindowService::setFocusable(bool) noexcept {}

void AndroidWindowService::suspendScreenSaver(HaylenCallback answer) noexcept {
    JavaBridge::keepScreenOn(true);
    ContractAnswers::hold(answer)({.state = SystemAnswer::State::Granted});
}

void AndroidWindowService::resumeScreenSaver(HaylenCallback answer) noexcept {
    JavaBridge::keepScreenOn(false);
    ContractAnswers::hold(answer)({.state = SystemAnswer::State::Granted});
}

void AndroidWindowService::setFrameRate(std::int32_t framesPerSecond) noexcept {
    AndroidRuntime::get().setFrameRate(framesPerSecond);
}

void AndroidWindowService::setMaxPixelDensity(float cap) noexcept {
    AndroidRuntime::get().setMaxPixelDensity(cap);
}

} // namespace haylen::platform
