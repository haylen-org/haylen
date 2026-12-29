#include "runtime/ServiceWindow.hpp"

#include <cmath>
#include <stdexcept>
#include <string>
#include <utility>

#include "haylen/platform/ContractAnswers.hpp"
#include "haylen/platform/FullscreenTarget.hpp"
#include "platform/ContractDisplays.hpp"
#include "platform/ContractScreen.hpp"
#include "platform/ContractWindow.hpp"
#include "platform/LaunchStack.hpp"
#include "platform/RuntimeServices.hpp"
#include "runtime/Player.hpp"
#include "runtime/Process.hpp"

namespace haylen::platform {

bool ServiceWindow::isResizable() const noexcept {
    return style.resizable;
}

void ServiceWindow::setResizable(bool value) {
    style.resizable = value;
    applyStyle();
}

void ServiceWindow::setKeyboardVisible(bool value) {
    textInput.setKeyboardVisible(value);
}

math::Vec2 ServiceWindow::getFramebufferSize() const noexcept {
    return window.getFramebufferSize();
}

float ServiceWindow::getPixelDensity() const noexcept {
    return window.getPixelDensity();
}

bool ServiceWindow::isFullscreen() const noexcept {
    return window.isFullscreen();
}

// The window fills the display that shows it, in the mode that the system picks.
void ServiceWindow::applyFullscreen(bool value, std::function<void(SystemAnswer answer)> callback) {
    if (!value) {
        window.leaveFullscreen(ContractAnswers::make(std::move(callback)));
        return;
    }

    applyFullscreenTarget({}, std::move(callback));
}

void ServiceWindow::requireFullscreenTarget(const Fullscreen& value) const {
    static_cast<void>(FullscreenTarget::resolve(ContractDisplays::read(systemDisplays), systemDisplays.getWindowDisplayId(), value));
}

// The engine finds the display and the mode among the displays of the platform, and the platform answers whether its window can take them.
void ServiceWindow::applyFullscreenTarget(const Fullscreen& value, std::function<void(SystemAnswer answer)> callback) {
    const FullscreenTarget target = FullscreenTarget::resolve(ContractDisplays::read(systemDisplays), systemDisplays.getWindowDisplayId(), value);
    window.enterFullscreen(ContractWindow::write(target), ContractAnswers::make(std::move(callback)));
}

void ServiceWindow::setTitle(std::string_view value) {
    window.setTitle(value);
}

void ServiceWindow::applyCursor(Cursor value) {
    window.setCursor(ContractWindow::write(value));
}

void ServiceWindow::applyMouseMode(MouseMode value, MouseModeOptions options, std::function<void(SystemAnswer answer)> callback) {
    window.setMouseMode(ContractWindow::write(value), {.raw = options.raw}, ContractAnswers::make(std::move(callback)));
}

bool ServiceWindow::canBeTransparent() const noexcept {
    return window.canBeTransparent();
}

void ServiceWindow::closeWindow() {
    window.close();
}

void ServiceWindow::endSplashScreen(float fadeOutSeconds) {
    window.endSplashScreen(fadeOutSeconds);
}

// A launched app quits back to the app that launched it, which takes over the same window.
void ServiceWindow::requestQuit() {
    if (!launchStack.isLaunched()) {
        window.requestClose();
    }
}

// An app that another app launched quits back to that app on every platform.
bool ServiceWindow::canQuit() const noexcept {
    return launchStack.isLaunched() || window.canQuit();
}

Orientation ServiceWindow::getOrientation() const {
    return ContractScreen::read(deviceScreen.getOrientation());
}

// A screen without the service answers with the sentence of its description.
void ServiceWindow::applyOrientationLock(Orientation value, std::function<void(SystemAnswer answer)> callback) {
    if (!deviceScreen.isPresent()) {
        callback({.state = SystemAnswer::State::Unsupported, .message = std::string(DeviceScreenClient::kAbsent)});
        return;
    }

    deviceScreen.lockOrientation(ContractScreen::write(value), ContractAnswers::make(std::move(callback)));
}

std::optional<Fold> ServiceWindow::getFold() const {
    return ContractScreen::read(deviceScreen.getFold());
}

void ServiceWindow::getCutouts(std::vector<math::Rect2D>& cutouts) const {
    ContractScreen::read(deviceScreen.getCutouts(), cutouts);
}

math::Insets ServiceWindow::getSafeAreaInsets() const noexcept {
    return ContractScreen::read(deviceScreen.getSafeAreaInsets());
}

bool ServiceWindow::isRound() const noexcept {
    return deviceScreen.isRound();
}

Ambient ServiceWindow::getAmbient() const noexcept {
    return ContractScreen::read(deviceScreen.getAmbient());
}

float ServiceWindow::getStatusBarHeight() const noexcept {
    return deviceScreen.getStatusBarHeight();
}

bool ServiceWindow::isTakingFrames() const noexcept {
    return window.isTakingFrames();
}

void ServiceWindow::applyStatusBar(StatusBar value) {
    deviceScreen.setStatusBar(ContractScreen::write(value));
}

void ServiceWindow::applyNavigationBar(bool visible) {
    deviceScreen.setNavigationBarVisible(visible);
}

Window::SystemGestures ServiceWindow::getSystemGestures() const noexcept {
    return systemGestures;
}

void ServiceWindow::setSystemGestures(SystemGestures value) {
    systemGestures = value;
    deviceScreen.setSystemGestures(ContractScreen::write(value));
}

ServiceWindow::ServiceWindow(core::Kernel& kernel, const LaunchStack& launches) : launchStack(launches), system(RuntimeServices::require<SystemClient>(kernel)), window(RuntimeServices::require<WindowClient>(kernel)), windowSize(RuntimeServices::find<WindowSizeClient>(kernel)), systemDisplays(RuntimeServices::require<SystemDisplaysClient>(kernel)), deviceScreen(RuntimeServices::find<DeviceScreenClient>(kernel)), desktop(RuntimeServices::find<DesktopClient>(kernel)), platformText(RuntimeServices::find<TextInputClient>(kernel)) {}

bool ServiceWindow::hasPointerDevice() const noexcept {
    return system.hasPointerDevice();
}

bool ServiceWindow::hasKeyRepeats() const noexcept {
    return system.hasKeyRepeats();
}

bool ServiceWindow::hasEdgeBack() const noexcept {
    return system.hasEdgeBack();
}

bool ServiceWindow::isScreenKeptOn() const noexcept {
    return screenKeptOn;
}

void ServiceWindow::applyKeepScreenOn(bool value, std::function<void(SystemAnswer answer)> callback) {
    screenKeptOn = value;
    if (value) {
        window.suspendScreenSaver(ContractAnswers::make(std::move(callback)));
        return;
    }

    window.resumeScreenSaver(ContractAnswers::make(std::move(callback)));
}

// The driver of the frames keeps the rate of the app, and the window hands it to what paces the display, such as a display link or the vote of an Android window. A plain number of the contract says every refresh with 0.
void ServiceWindow::applyFrameRate(std::optional<int> value) {
    const int rate = value.value_or(0);
    Process::getCurrent().getFrameDriver().setFrameRate(rate);
    window.setFrameRate(rate);
}

std::optional<int> ServiceWindow::pickFrameRate(std::optional<int> asked) const noexcept {
    const int picked = Process::getCurrent().pickFrameRate(asked.value_or(0));
    return picked > 0 ? std::optional(picked) : std::nullopt;
}

bool ServiceWindow::isVsync() const noexcept {
    return vsync;
}

// The service keeps the choice for the surfaces that it describes later, such as the one of an Android app that comes back, and the device follows it now.
void ServiceWindow::setVsync(bool value) {
    if (value == vsync) {
        return;
    }

    vsync = value;
    window.setVsync(value);
    Player::followVsync();
}

std::optional<float> ServiceWindow::getMaxPixelDensity() const noexcept {
    return maxPixelDensity;
}

void ServiceWindow::setMaxPixelDensity(std::optional<float> value) {
    requireMaxPixelDensity(value);

    if (value == maxPixelDensity) {
        return;
    }

    maxPixelDensity = value;
    window.setMaxPixelDensity(value.value_or(0.0F));
    Player::followSurface();
}

bool ServiceWindow::isTransparent() const noexcept {
    return style.transparent;
}

void ServiceWindow::setTransparent(bool value) {
    if (value && !canBeTransparent()) {
        throw std::logic_error("The window opened opaque, so it cannot turn transparent. Set \"window.transparent\" in \"haylen.json\" to open a window that can.");
    }

    style.transparent = value;
    applyStyle();
}

bool ServiceWindow::isDecorated() const noexcept {
    return style.decorated;
}

void ServiceWindow::setDecorated(bool value) {
    style.decorated = value;
    applyStyle();
}

bool ServiceWindow::isAlwaysOnTop() const noexcept {
    return style.alwaysOnTop;
}

void ServiceWindow::setAlwaysOnTop(bool value) {
    style.alwaysOnTop = value;
    applyStyle();
}

bool ServiceWindow::isShownInTaskbar() const noexcept {
    return style.shownInTaskbar;
}

void ServiceWindow::setShowInTaskbar(bool value) {
    style.shownInTaskbar = value;
    applyStyle();
}

bool ServiceWindow::isFocusable() const noexcept {
    return focusable;
}

void ServiceWindow::setFocusable(bool value) {
    focusable = value;
    window.setFocusable(value);
}

math::Rect2D ServiceWindow::getFrame() const {
    return systemDisplays.getWindowFrame();
}

// A window without a desktop to place it on, such as a window of visionOS in the space around the person, takes the size alone where the platform lets the app ask for one.
void ServiceWindow::setFrame(const math::Rect2D& value) {
    if (!std::isfinite(value.x) || !std::isfinite(value.y) || !std::isfinite(value.width) || !std::isfinite(value.height)) {
        throw std::invalid_argument("The frame of the window has a number that is not finite. Give its position and its size in points of the desktop.");
    }

    if (desktop.isPresent()) {
        desktop.setWindowFrame(value);
        return;
    }

    windowSize.requestSize(value.getSize());
}

Window::Passthrough ServiceWindow::getMousePassthrough() const noexcept {
    return passthrough;
}

// A window without a desktop, such as the screen of a phone, takes every touch and stays where the system shows it.
void ServiceWindow::setMousePassthrough(Passthrough mode, std::span<const math::Polygon2D::Outline> regions) {
    passthrough = mode;
    if (desktop.isPresent()) {
        desktop.setMousePassthrough(ContractDesktop::write(mode), passthroughRegions.write(regions));
    }
}

void ServiceWindow::startDrag() {
    if (desktop.isPresent()) {
        desktop.startWindowDrag();
    }
}

// A window without a desktop fills its screen or the place that the system gives it, so it takes no style of its own.
void ServiceWindow::applyStyle() {
    if (desktop.isPresent()) {
        desktop.setWindowStyle(ContractDesktop::write(style));
    }
}

} // namespace haylen::platform
