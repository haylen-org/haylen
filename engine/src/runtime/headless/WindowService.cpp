#include "runtime/headless/WindowService.hpp"

#include <string>

#include "haylen/platform/ContractAnswers.hpp"
#include "platform/ContractWindow.hpp"
#include "runtime/headless/Device.hpp"

namespace haylen::platform::headless {

void WindowService::openFor(gpu::Api value) {
    device.openWindowFor(value);
}

gpu::Api WindowService::getApi() noexcept {
    return device.getWindowApi();
}

bool WindowService::hasArea() noexcept {
    return device.getSurfaceSize().hasArea();
}

GpuSurface WindowService::getSurface() {
    return device.getSurface();
}

// The null device keeps no context that the platform could take.
bool WindowService::isContextLost() noexcept {
    return false;
}

void WindowService::renewContext() {}

void WindowService::closeSurface() noexcept {
    device.closeSurface();
}

math::Vec2 WindowService::getFramebufferSize() noexcept {
    return device.getFramebufferSize();
}

float WindowService::getPixelDensity() noexcept {
    return device.getPixelDensity();
}

bool WindowService::isFullscreen() noexcept {
    return device.isFullscreen();
}

void WindowService::enterFullscreen(const WindowClient::FullscreenTarget& target, HaylenCallback answer) {
    device.enterFullscreen({.display = std::string(target.display), .mode = ContractWindow::readMode(target)}, ContractAnswers::hold(answer));
}

void WindowService::leaveFullscreen(HaylenCallback answer) noexcept {
    device.leaveFullscreen(ContractAnswers::hold(answer));
}

void WindowService::setTitle(std::string_view value) noexcept {
    device.setTitle(value);
}

void WindowService::setCursor(WindowClient::Cursor value) noexcept {
    device.setCursor(ContractWindow::read(value));
}

void WindowService::setMouseMode(WindowClient::MouseMode, const WindowClient::MouseModeOptions&, HaylenCallback answer) noexcept {
    device.setMouseMode(ContractAnswers::hold(answer));
}

bool WindowService::canBeTransparent() noexcept {
    return device.canBeTransparent();
}

bool WindowService::isTakingFrames() noexcept {
    return device.isTakingFrames();
}

void WindowService::requestClose() noexcept {
    device.requestClose();
}

void WindowService::close() noexcept {
    device.close();
}

// The headless device stands for a desktop, whose processes end when their app quits.
bool WindowService::canQuit() noexcept {
    return true;
}

// The headless window shows no splash of its own.
void WindowService::endSplashScreen(float) noexcept {}

bool WindowService::pumpHaltedEvents() noexcept {
    return device.pumpHaltedEvents();
}

void WindowService::setFocusable(bool value) noexcept {
    device.setFocusable(value);
}

void WindowService::suspendScreenSaver(HaylenCallback answer) noexcept {
    device.keepScreenOn(true, ContractAnswers::hold(answer));
}

void WindowService::resumeScreenSaver(HaylenCallback answer) noexcept {
    device.keepScreenOn(false, ContractAnswers::hold(answer));
}

void WindowService::setFrameRate(std::int32_t framesPerSecond) noexcept {
    device.setFrameRate(framesPerSecond);
}

void WindowService::setVsync(bool value) noexcept {
    device.setVsync(value);
}

void WindowService::setMaxPixelDensity(float cap) noexcept {
    device.setMaxPixelDensity(cap);
}

} // namespace haylen::platform::headless
