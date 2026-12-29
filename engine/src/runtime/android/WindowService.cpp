#include "runtime/android/WindowService.hpp"

#include <functional>
#include <utility>

#include "haylen/gpu/Surface.hpp"
#include "haylen/platform/ContractAnswers.hpp"
#include "haylen/platform/SystemDisplaysClient.hpp"
#include "haylen/platform/Window.hpp"
#include "platform/ContractOutputs.hpp"
#include "platform/ContractWindow.hpp"
#include "platform/RuntimeServices.hpp"
#include "runtime/NativeWindow.hpp"
#include "runtime/Player.hpp"
#include "runtime/android/Activity.hpp"
#include "runtime/android/Pointer.hpp"
#include "runtime/android/Runtime.hpp"

namespace haylen::platform::android {

WindowService::WindowService(std::shared_ptr<Activity> reporter, std::shared_ptr<Runtime> frames, std::shared_ptr<Pointer> mouse) : activity(std::move(reporter)), runtime(std::move(frames)), pointer(std::move(mouse)) {}

void WindowService::openFor(gpu::Api api) {
    runtime->getGraphics().open(api);
}

gpu::Api WindowService::getApi() noexcept {
    return runtime->getGraphics().getApi();
}

// A device starts while the activity has no window, detached until the window comes, as it does when the window goes.
bool WindowService::hasArea() noexcept {
    return true;
}

GpuSurface WindowService::getSurface() {
    bool detached = false;
    const gpu::Surface surface = runtime->getGraphics().describeWindow(detached);
    GpuSurface described = ContractOutputs::write(surface);
    described.detached = detached;
    return described;
}

// The context of the activity is ready for a new device whenever it lost the one before.
bool WindowService::isContextLost() noexcept {
    return false;
}

void WindowService::renewContext() {
    runtime->getGraphics().renewContext();
}

void WindowService::closeSurface() noexcept {
    runtime->getGraphics().close();
}

math::Vec2 WindowService::getFramebufferSize() noexcept {
    return NativeWindow::getFramebufferSize();
}

// The activity reports the window pixels per point, the density of the display, and the window the framebuffer pixels per window pixel.
float WindowService::getPixelDensity() noexcept {
    return activity->getDensity() * NativeWindow::getScale();
}

bool WindowService::isFullscreen() noexcept {
    return true;
}

// The window of an Android app always covers the screen that shows it, in the mode that the system picks.
void WindowService::enterFullscreen(const WindowClient::FullscreenTarget& target, HaylenCallback answer) {
    const std::function<void(SystemAnswer answer)> reply = ContractAnswers::hold(answer);
    const SystemDisplaysClient displays = RuntimeServices::require<SystemDisplaysClient>(Player::getKernel());
    if (target.display != displays.getWindowDisplayId() || target.exclusive) {
        reply({.state = SystemAnswer::State::Unsupported, .message = "The window of this platform stays on the display that shows it, in the mode that the system picks."});
        return;
    }

    reply({.state = SystemAnswer::State::Granted});
}

void WindowService::leaveFullscreen(HaylenCallback answer) noexcept {
    ContractAnswers::hold(answer)({.state = SystemAnswer::State::Unsupported, .message = "An Android app always covers its screen, so it never leaves fullscreen."});
}

void WindowService::setTitle(std::string_view) noexcept {}

void WindowService::setCursor(WindowClient::Cursor value) noexcept {
    pointer->setCursor(ContractWindow::read(value));
}

void WindowService::setMouseMode(WindowClient::MouseMode mode, const WindowClient::MouseModeOptions& options, HaylenCallback answer) noexcept {
    ContractAnswers::hold(answer)(pointer->setMouseMode(ContractWindow::read(mode), options.raw));
}

bool WindowService::canBeTransparent() noexcept {
    return false;
}

// The frame thread draws for each refresh of the display while the activity has a window.
bool WindowService::isTakingFrames() noexcept {
    return true;
}

void WindowService::requestClose() noexcept {
    runtime->requestQuit();
}

void WindowService::close() noexcept {
    runtime->quit();
}

// A quit finishes the activity like the back button does.
bool WindowService::canQuit() noexcept {
    return true;
}

void WindowService::endSplashScreen(float fadeOutSeconds) noexcept {
    activity->endSplashScreen(fadeOutSeconds);
}

// The UI thread hands the frame thread its lifecycle and input through a queue that waits for the halt to end, and only the end of the window or the activity holds the UI thread until the frame thread handles it.
bool WindowService::pumpHaltedEvents() noexcept {
    return runtime->isEnding();
}

// The activity decides where the focus goes.
void WindowService::setFocusable(bool) noexcept {}

void WindowService::suspendScreenSaver(HaylenCallback answer) noexcept {
    activity->keepScreenOn(true);
    ContractAnswers::hold(answer)({.state = SystemAnswer::State::Granted});
}

void WindowService::resumeScreenSaver(HaylenCallback answer) noexcept {
    activity->keepScreenOn(false);
    ContractAnswers::hold(answer)({.state = SystemAnswer::State::Granted});
}

void WindowService::setFrameRate(std::int32_t framesPerSecond) noexcept {
    runtime->setFrameRate(framesPerSecond);
}

void WindowService::setVsync(bool value) noexcept {
    runtime->setVsync(value);
}

void WindowService::setMaxPixelDensity(float cap) noexcept {
    runtime->setMaxPixelDensity(cap);
}

} // namespace haylen::platform::android
