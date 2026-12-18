#include "platform/headless/HeadlessWindowService.hpp"

#include <string>

#include "platform/ContractAnswers.hpp"
#include "platform/ContractWindow.hpp"
#include "platform/headless/HeadlessDevice.hpp"

namespace haylen::platform {

void HeadlessWindowService::openFor(GpuApi value) {
    device.openWindowFor(value);
}

GpuApi HeadlessWindowService::getApi() noexcept {
    return device.getWindowApi();
}

bool HeadlessWindowService::hasArea() noexcept {
    return device.getSurfaceSize().hasArea();
}

GpuSurface HeadlessWindowService::getSurface() {
    return device.getSurface();
}

// The null device keeps no context that the platform could take.
bool HeadlessWindowService::isContextLost() noexcept {
    return false;
}

void HeadlessWindowService::renewContext() {}

void HeadlessWindowService::closeSurface() noexcept {
    device.closeSurface();
}

math::Vec2 HeadlessWindowService::getFramebufferSize() noexcept {
    return device.getFramebufferSize();
}

float HeadlessWindowService::getDpiScale() noexcept {
    return device.getDpiScale();
}

bool HeadlessWindowService::isFullscreen() noexcept {
    return device.isFullscreen();
}

void HeadlessWindowService::enterFullscreen(const WindowClient::FullscreenTarget& target, HaylenCallback answer) {
    device.enterFullscreen({.display = std::string(target.display), .mode = ContractWindow::readMode(target)}, ContractAnswers::hold(answer));
}

void HeadlessWindowService::leaveFullscreen(HaylenCallback answer) noexcept {
    device.leaveFullscreen(ContractAnswers::hold(answer));
}

void HeadlessWindowService::setTitle(std::string_view value) noexcept {
    device.setTitle(value);
}

void HeadlessWindowService::setCursor(WindowClient::Cursor value) noexcept {
    device.setCursor(ContractWindow::read(value));
}

void HeadlessWindowService::setMouseMode(WindowClient::MouseMode, HaylenCallback answer) noexcept {
    device.setMouseMode(ContractAnswers::hold(answer));
}

bool HeadlessWindowService::canBeTransparent() noexcept {
    return device.canBeTransparent();
}

bool HeadlessWindowService::isTakingFrames() noexcept {
    return device.isTakingFrames();
}

void HeadlessWindowService::requestClose() noexcept {
    device.requestClose();
}

void HeadlessWindowService::close() noexcept {
    device.close();
}

// The headless device stands for a desktop, whose processes end when their app quits.
bool HeadlessWindowService::canQuit() noexcept {
    return true;
}

// The headless window shows no splash of its own.
void HeadlessWindowService::endSplashScreen(float) noexcept {}

bool HeadlessWindowService::pumpHaltedEvents() noexcept {
    return device.pumpHaltedEvents();
}

void HeadlessWindowService::setFocusable(bool value) noexcept {
    device.setFocusable(value);
}

void HeadlessWindowService::suspendScreenSaver(HaylenCallback answer) noexcept {
    device.keepScreenOn(true, ContractAnswers::hold(answer));
}

void HeadlessWindowService::resumeScreenSaver(HaylenCallback answer) noexcept {
    device.keepScreenOn(false, ContractAnswers::hold(answer));
}

void HeadlessWindowService::setFrameRate(std::int32_t framesPerSecond) noexcept {
    device.setFrameRate(framesPerSecond);
}

void HeadlessWindowService::setMaxPixelDensity(float cap) noexcept {
    device.setMaxPixelDensity(cap);
}

} // namespace haylen::platform
