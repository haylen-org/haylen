#include "platform/android/AndroidWindowService.hpp"

#include <format>
#include <functional>
#include <utility>

#include "haylen/gpu/Surface.hpp"
#include "haylen/platform/SystemDisplaysClient.hpp"
#include "haylen/platform/Window.hpp"
#include "platform/ContractAnswers.hpp"
#include "platform/ContractOutputs.hpp"
#include "platform/ContractWindow.hpp"
#include "platform/NativeWindow.hpp"
#include "platform/Player.hpp"
#include "platform/RuntimeServices.hpp"
#include "platform/android/AndroidActivity.hpp"
#include "platform/android/AndroidRuntime.hpp"

namespace haylen::platform {

AndroidWindowService::AndroidWindowService(std::shared_ptr<AndroidActivity> reporter, std::shared_ptr<AndroidRuntime> frames) : activity(std::move(reporter)), runtime(std::move(frames)) {}

void AndroidWindowService::openFor(GpuApi api) {
    runtime->getGraphics().open(ContractWindow::read(api));
}

GpuApi AndroidWindowService::getApi() noexcept {
    return ContractWindow::write(runtime->getGraphics().getApi());
}

// A device starts while the activity has no window, detached until the window comes, as it does when the window goes.
bool AndroidWindowService::hasArea() noexcept {
    return true;
}

GpuSurface AndroidWindowService::getSurface() {
    bool detached = false;
    const gpu::Surface surface = runtime->getGraphics().describeWindow(detached);
    GpuSurface described = ContractOutputs::write(surface);
    described.detached = detached;
    return described;
}

// The context of the activity is ready for a new device whenever it lost the one before.
bool AndroidWindowService::isContextLost() noexcept {
    return false;
}

void AndroidWindowService::renewContext() {
    runtime->getGraphics().renewContext();
}

void AndroidWindowService::closeSurface() noexcept {
    runtime->getGraphics().close();
}

math::Vec2 AndroidWindowService::getFramebufferSize() noexcept {
    return NativeWindow::getFramebufferSize();
}

// The activity reports the window pixels per point, the density of the display, and the window the framebuffer pixels per window pixel.
float AndroidWindowService::getDpiScale() noexcept {
    return activity->getDensity() * NativeWindow::getScale();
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
    runtime->requestQuit();
}

void AndroidWindowService::close() noexcept {
    runtime->quit();
}

// A quit finishes the activity like the back button does.
bool AndroidWindowService::canQuit() noexcept {
    return true;
}

void AndroidWindowService::endSplashScreen(float fadeOutSeconds) noexcept {
    activity->endSplashScreen(fadeOutSeconds);
}

// The UI thread hands the frame thread its lifecycle and input through a queue that waits for the halt to end, and only the end of the window or the activity holds the UI thread until the frame thread handles it.
bool AndroidWindowService::pumpHaltedEvents() noexcept {
    return runtime->isEnding();
}

// The activity decides where the focus goes.
void AndroidWindowService::setFocusable(bool) noexcept {}

void AndroidWindowService::suspendScreenSaver(HaylenCallback answer) noexcept {
    activity->keepScreenOn(true);
    ContractAnswers::hold(answer)({.state = SystemAnswer::State::Granted});
}

void AndroidWindowService::resumeScreenSaver(HaylenCallback answer) noexcept {
    activity->keepScreenOn(false);
    ContractAnswers::hold(answer)({.state = SystemAnswer::State::Granted});
}

void AndroidWindowService::setFrameRate(std::int32_t framesPerSecond) noexcept {
    runtime->setFrameRate(framesPerSecond);
}

void AndroidWindowService::setMaxPixelDensity(float cap) noexcept {
    runtime->setMaxPixelDensity(cap);
}

} // namespace haylen::platform
