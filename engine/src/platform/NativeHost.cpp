#include "platform/NativeHost.hpp"

#include <stdexcept>
#include <string>
#include <utility>

#include "haylen/platform/WindowSizeClient.hpp"
#include "platform/ContractAnswers.hpp"
#include "platform/ContractDisplays.hpp"
#include "platform/ContractScreen.hpp"
#include "platform/Player.hpp"
#include "platform/RuntimeServices.hpp"
#include "platform/Services.hpp"

namespace haylen::platform {

bool NativeHost::isResizable() const noexcept {
    return style.resizable;
}

void NativeHost::setResizable(bool value) {
    style.resizable = value;
    applyStyle();
}

void NativeHost::setKeyboardVisible(bool value) {
    textInput.setKeyboardVisible(value);
}

// A launched app quits back to the app that launched it, which takes over the same window.
void NativeHost::requestQuit() {
    if (!launched) {
        requestWindowClose();
    }
}

// An app that another app launched quits back to that app on every platform.
bool NativeHost::canQuit() const noexcept {
    return launched || allowsQuit();
}

Orientation NativeHost::getOrientation() const {
    return ContractScreen::read(deviceScreen.getOrientation());
}

// A screen without the service answers with the sentence of its description.
void NativeHost::applyOrientationLock(Orientation value, std::function<void(SystemAnswer answer)> callback) {
    if (!deviceScreen.isPresent()) {
        callback({.state = SystemAnswer::State::Unsupported, .message = std::string(DeviceScreenClient::kAbsent)});
        return;
    }

    deviceScreen.lockOrientation(ContractScreen::write(value), ContractAnswers::make(std::move(callback)));
}

std::optional<Fold> NativeHost::getFold() const {
    return ContractScreen::read(deviceScreen.getFold());
}

void NativeHost::getCutouts(std::vector<math::Rect>& cutouts) const {
    ContractScreen::read(deviceScreen.getCutouts(), cutouts);
}

Window::StatusBar NativeHost::getStatusBar() const noexcept {
    return statusBar;
}

void NativeHost::setStatusBar(StatusBar value) {
    statusBar = value;
    deviceScreen.setStatusBar(ContractScreen::write(value));
}

Window::SystemGestures NativeHost::getSystemGestures() const noexcept {
    return systemGestures;
}

void NativeHost::setSystemGestures(SystemGestures value) {
    systemGestures = value;
    deviceScreen.setSystemGestures(ContractScreen::write(value));
}

// The services of the runtime exist once the plugins of the process started, before the player of the first app makes its host.
NativeHost::NativeHost() : system(RuntimeServices::require<SystemClient>(Player::getKernel())), systemDisplays(RuntimeServices::require<SystemDisplaysClient>(Player::getKernel())), deviceScreen(RuntimeServices::find<DeviceScreenClient>(Player::getKernel())), desktop(RuntimeServices::find<DesktopClient>(Player::getKernel())), platformText(RuntimeServices::find<TextInputClient>(Player::getKernel())) {}

bool NativeHost::hasPointerDevice() const noexcept {
    return system.hasPointerDevice();
}

bool NativeHost::hasKeyRepeats() const noexcept {
    return system.hasKeyRepeats();
}

bool NativeHost::isScreenKeptOn() const noexcept {
    return screenKeptOn;
}

void NativeHost::applyKeepScreenOn(bool value, std::function<void(SystemAnswer answer)> callback) {
    screenKeptOn = value;
    setScreenSaverSuspended(value, std::move(callback));
}

int NativeHost::getFrameRate() const noexcept {
    return frameRate;
}

void NativeHost::setFrameRate(int value) {
    requireFrameRate(value);
    frameRate = value;
    applyFrameRate(value);
}

float NativeHost::getMaxPixelDensity() const noexcept {
    return maxPixelDensity;
}

void NativeHost::setMaxPixelDensity(float value) {
    requireMaxPixelDensity(value);

    if (value == maxPixelDensity) {
        return;
    }

    maxPixelDensity = value;
    applyMaxPixelDensity(value);
}

bool NativeHost::isTransparent() const noexcept {
    return style.transparent;
}

void NativeHost::setTransparent(bool value) {
    if (value && !canBeTransparent()) {
        throw std::logic_error("The window opened opaque, so it cannot turn transparent. Set \"window.transparent\" in \"haylen.json\" to open a window that can.");
    }

    style.transparent = value;
    applyStyle();
}

bool NativeHost::isDecorated() const noexcept {
    return style.decorated;
}

void NativeHost::setDecorated(bool value) {
    style.decorated = value;
    applyStyle();
}

bool NativeHost::isAlwaysOnTop() const noexcept {
    return style.alwaysOnTop;
}

void NativeHost::setAlwaysOnTop(bool value) {
    style.alwaysOnTop = value;
    applyStyle();
}

bool NativeHost::isShownInTaskbar() const noexcept {
    return style.shownInTaskbar;
}

void NativeHost::setShowInTaskbar(bool value) {
    style.shownInTaskbar = value;
    applyStyle();
}

bool NativeHost::isFocusable() const noexcept {
    return focusable;
}

void NativeHost::setFocusable(bool value) {
    focusable = value;
    setWindowFocusable(value);
}

math::Rect NativeHost::getFrame() const {
    return systemDisplays.getWindowFrame();
}

// A window without a desktop to place it on, such as a window of visionOS in the space around the person, takes the size alone where the platform lets the app ask for one.
void NativeHost::setFrame(const math::Rect& value) {
    if (desktop.isPresent()) {
        desktop.setWindowFrame(value);
        return;
    }

    RuntimeServices::find<WindowSizeClient>(getKernel()).requestSize(value.getSize());
}

Window::Passthrough NativeHost::getMousePassthrough() const noexcept {
    return passthrough;
}

void NativeHost::setMousePassthrough(Passthrough mode, std::span<const math::Polygon::Outline> regions) {
    passthrough = mode;
    desktop.setMousePassthrough(ContractDesktop::write(mode), passthroughRegions.write(regions));
}

void NativeHost::startDrag() {
    desktop.startWindowDrag();
}

FullscreenTarget NativeHost::resolveFullscreen(const Fullscreen& value) const {
    return FullscreenTarget::resolve(ContractDisplays::read(systemDisplays), systemDisplays.getWindowDisplayId(), value);
}

void NativeHost::applyFullscreenTarget(const Fullscreen& value, std::function<void(SystemAnswer answer)> callback) {
    const FullscreenTarget target = resolveFullscreen(value);
    if (target.display.id != systemDisplays.getWindowDisplayId() || target.mode) {
        callback({.state = SystemAnswer::State::Unsupported, .message = "The window of this platform stays on the display that shows it, in the mode that the system picks."});
        return;
    }

    setFullscreen(true, std::move(callback));
}

void NativeHost::openOutput(std::uint32_t number, std::string_view, const Output::Options&) {
    refuseOutput(number, "This platform shows the app on the display of its window alone.");
}

void NativeHost::closeOutput(std::uint32_t number) {
    refusedOutputs.erase(number);
}

NativeHost::OutputReport NativeHost::getOutputReport(std::uint32_t number) const {
    const auto found = refusedOutputs.find(number);
    return found != refusedOutputs.end() ? found->second : OutputReport{.ending = Output::Ending::Unsupported};
}

void NativeHost::setExternalDisplays(bool) {}

void NativeHost::refuseOutput(std::uint32_t number, std::string reason) {
    refusedOutputs[number] = {.ending = Output::Ending::Unsupported, .reason = std::move(reason)};
    Player::postEvent({.type = Event::Type::OutputChanged, .output = number});
}

// A window without a desktop fills its screen or the place that the system gives it, so it takes no style of its own.
void NativeHost::applyStyle() {
    if (!isFullscreen() && desktop.isPresent()) {
        desktop.setWindowStyle(ContractDesktop::write(style));
    }
}

bool NativeHost::isFrameTransparent() const noexcept {
    return style.transparent;
}

math::Insets NativeHost::getSafeAreaInsets() const {
    return ContractScreen::read(deviceScreen.getSafeAreaInsets());
}

float NativeHost::getStatusBarHeight() const {
    return deviceScreen.getStatusBarHeight();
}

math::Insets NativeHost::getReservedInsets() const {
    return getNativeViews().getReservedInsets();
}

bool NativeHost::isAppCovered() const {
    return getNativeViews().isAppCovered();
}

core::Kernel& NativeHost::getKernel() noexcept {
    return Player::getKernel();
}

NativeViews& NativeHost::getNativeViews() noexcept {
    static NativeViews& views = *new NativeViews();
    return views;
}

} // namespace haylen::platform
