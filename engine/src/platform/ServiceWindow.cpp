#include "platform/ServiceWindow.hpp"

#include <stdexcept>
#include <string>
#include <utility>

#include "haylen/platform/AudioOutputClient.hpp"
#include "haylen/platform/FullscreenTarget.hpp"
#include "haylen/platform/WindowSizeClient.hpp"
#include "platform/ContractAnswers.hpp"
#include "platform/ContractDisplays.hpp"
#include "platform/ContractScreen.hpp"
#include "platform/ContractWindow.hpp"
#include "platform/NativeWindow.hpp"
#include "platform/Player.hpp"
#include "platform/Process.hpp"
#include "platform/RuntimeServices.hpp"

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

float ServiceWindow::getDpiScale() const noexcept {
    return window.getDpiScale();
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

// The engine finds the display and the mode among the displays of the platform, and the platform answers whether its window can take them.
void ServiceWindow::applyFullscreenTarget(const Fullscreen& value, std::function<void(SystemAnswer answer)> callback) {
    const FullscreenTarget target = FullscreenTarget::resolve(ContractDisplays::read(systemDisplays), systemDisplays.getWindowDisplayId(), value);
    window.enterFullscreen(ContractWindow::write(target), ContractAnswers::make(std::move(callback)));
}

void ServiceWindow::setTitle(std::string_view value) {
    window.setTitle(value);
}

void ServiceWindow::setCursor(Cursor value) {
    window.setCursor(ContractWindow::write(value));
}

void ServiceWindow::applyMouseMode(MouseMode value, std::function<void(SystemAnswer answer)> callback) {
    window.setMouseMode(ContractWindow::write(value), ContractAnswers::make(std::move(callback)));
}

bool ServiceWindow::canBeTransparent() const noexcept {
    return window.canBeTransparent();
}

bool ServiceWindow::isTakingFrames() const noexcept {
    return window.isTakingFrames();
}

bool ServiceWindow::pumpHaltedEvents() {
    return window.pumpHaltedEvents();
}

void ServiceWindow::closeWindow() {
    window.close();
}

void ServiceWindow::endSplashScreen(float fadeOutSeconds) {
    window.endSplashScreen(fadeOutSeconds);
}

// A launched app quits back to the app that launched it, which takes over the same window.
void ServiceWindow::requestQuit() {
    if (!isLaunched()) {
        window.requestClose();
    }
}

// An app that another app launched quits back to that app on every platform.
bool ServiceWindow::canQuit() const noexcept {
    return isLaunched() || window.canQuit();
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

void ServiceWindow::getCutouts(std::vector<math::Rect>& cutouts) const {
    ContractScreen::read(deviceScreen.getCutouts(), cutouts);
}

Window::StatusBar ServiceWindow::getStatusBar() const noexcept {
    return statusBar;
}

void ServiceWindow::setStatusBar(StatusBar value) {
    statusBar = value;
    deviceScreen.setStatusBar(ContractScreen::write(value));
}

Window::SystemGestures ServiceWindow::getSystemGestures() const noexcept {
    return systemGestures;
}

void ServiceWindow::setSystemGestures(SystemGestures value) {
    systemGestures = value;
    deviceScreen.setSystemGestures(ContractScreen::write(value));
}

// The services of the runtime exist once the plugins of the process started, before the player of the first app makes its host.
ServiceWindow::ServiceWindow() : system(RuntimeServices::require<SystemClient>(Player::getKernel())), window(RuntimeServices::require<WindowClient>(Player::getKernel())), systemDisplays(RuntimeServices::require<SystemDisplaysClient>(Player::getKernel())), deviceScreen(RuntimeServices::find<DeviceScreenClient>(Player::getKernel())), desktop(RuntimeServices::find<DesktopClient>(Player::getKernel())), platformText(RuntimeServices::find<TextInputClient>(Player::getKernel())) {}

bool ServiceWindow::hasPointerDevice() const noexcept {
    return system.hasPointerDevice();
}

bool ServiceWindow::hasKeyRepeats() const noexcept {
    return system.hasKeyRepeats();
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

int ServiceWindow::getFrameRate() const noexcept {
    return frameRate;
}

void ServiceWindow::setFrameRate(int value) {
    requireFrameRate(value);
    frameRate = value;
    window.setFrameRate(value);
}

float ServiceWindow::getMaxPixelDensity() const noexcept {
    return maxPixelDensity;
}

void ServiceWindow::setMaxPixelDensity(float value) {
    requireMaxPixelDensity(value);

    if (value == maxPixelDensity) {
        return;
    }

    maxPixelDensity = value;
    window.setMaxPixelDensity(value);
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

math::Rect ServiceWindow::getFrame() const {
    return systemDisplays.getWindowFrame();
}

// A window without a desktop to place it on, such as a window of visionOS in the space around the person, takes the size alone where the platform lets the app ask for one.
void ServiceWindow::setFrame(const math::Rect& value) {
    if (desktop.isPresent()) {
        desktop.setWindowFrame(value);
        return;
    }

    RuntimeServices::find<WindowSizeClient>(getKernel()).requestSize(value.getSize());
}

Window::Passthrough ServiceWindow::getMousePassthrough() const noexcept {
    return passthrough;
}

// A window without a desktop, such as the screen of a phone, takes every touch and stays where the system shows it.
void ServiceWindow::setMousePassthrough(Passthrough mode, std::span<const math::Polygon::Outline> regions) {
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

DesktopClient::Limits ServiceWindow::getWindowLimits() const noexcept {
    return desktop.getWindowLimits();
}

// A window without a desktop fills its screen or the place that the system gives it, so it takes no style of its own.
void ServiceWindow::applyStyle() {
    if (desktop.isPresent()) {
        desktop.setWindowStyle(ContractDesktop::write(style));
    }
}

bool ServiceWindow::isFrameTransparent() const noexcept {
    return style.transparent;
}

math::Insets ServiceWindow::getSafeAreaInsets() const {
    return ContractScreen::read(deviceScreen.getSafeAreaInsets());
}

float ServiceWindow::getStatusBarHeight() const {
    return deviceScreen.getStatusBarHeight();
}

// Native views reserve edges in the units that the system gives the window, which the engine reads in framebuffer pixels at the scale the window has in this frame.
math::Insets ServiceWindow::getReservedInsets() const {
    const math::Insets reserved = Process::getCurrent().getNativeViews().getReservedInsets();
    if (reserved == math::Insets{}) {
        return reserved;
    }

    const float scale = NativeWindow::getScale();
    return {.left = reserved.left * scale, .top = reserved.top * scale, .right = reserved.right * scale, .bottom = reserved.bottom * scale};
}

// The mix plays through the audio output of the runtime, or else through the device of the system where the audio library of the engine knows it, and the mixer of a runtime with neither keeps time without sound.
std::unique_ptr<gpu::Device> ServiceWindow::createGpuDevice() {
    return Player::takeGpuDevice();
}

audio::Mixer::Setup ServiceWindow::getAudioSetup() const {
    const AudioOutputClient output = RuntimeServices::find<AudioOutputClient>(Player::getKernel());
    const bool device = output.isPresent() || Player::getOptions().audioDevice;
    return {.device = device, .keepsTime = !device, .output = output};
}

bool ServiceWindow::canHaltFrames() const noexcept {
    return Player::getOptions().canHaltFrames;
}

bool ServiceWindow::isAppCovered() const {
    return Process::getCurrent().getNativeViews().isAppCovered();
}

core::Kernel& ServiceWindow::getKernel() noexcept {
    return Player::getKernel();
}

} // namespace haylen::platform
