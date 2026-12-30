#include "platform/EmbeddedWindow.hpp"

#include <algorithm>
#include <string>
#include <utility>

namespace haylen::platform {

void EmbeddedWindow::setSurface(math::Vec2 pixels, float density, const math::Insets& insets) noexcept {
    framebuffer = pixels;
    pixelDensity = density;
    safeArea = insets;
}

math::Vec2 EmbeddedWindow::getFramebufferSize() const noexcept {
    return framebuffer;
}

float EmbeddedWindow::getPixelDensity() const noexcept {
    return pixelDensity;
}

bool EmbeddedWindow::isFullscreen() const noexcept {
    return hostRequests.fullscreen;
}

bool EmbeddedWindow::isResizable() const noexcept {
    return resizable;
}

void EmbeddedWindow::setResizable(bool value) {
    resizable = value;
}

void EmbeddedWindow::setTitle(std::string_view value) {
    hostRequests.title = value;
}

// The plain keyboard of the system belongs to the app around it, whose view of the embedded app hands it the keys.
void EmbeddedWindow::setKeyboardVisible(bool) {}

// The embedded runtime ends the app once its engine stops running, so the request reaches nothing else.
void EmbeddedWindow::requestQuit() {}

bool EmbeddedWindow::canQuit() const noexcept {
    return true;
}

Orientation EmbeddedWindow::getOrientation() const {
    return framebuffer.y > framebuffer.x ? Orientation::Portrait : Orientation::Landscape;
}

std::optional<Fold> EmbeddedWindow::getFold() const {
    return std::nullopt;
}

void EmbeddedWindow::getCutouts(std::vector<math::Rect2D>& cutouts) const {
    cutouts.clear();
}

math::Insets EmbeddedWindow::getSafeAreaInsets() const noexcept {
    return safeArea;
}

// The view of a host app is a rectangle, whatever the screen around it.
bool EmbeddedWindow::isRound() const noexcept {
    return false;
}

// The host app keeps its view out of the ambient mode of a watch.
Ambient EmbeddedWindow::getAmbient() const noexcept {
    return {};
}

float EmbeddedWindow::getStatusBarHeight() const noexcept {
    return 0.0F;
}

bool EmbeddedWindow::isTakingFrames() const noexcept {
    return takingFrames;
}

Window::SystemGestures EmbeddedWindow::getSystemGestures() const noexcept {
    return systemGestures;
}

void EmbeddedWindow::setSystemGestures(SystemGestures value) {
    systemGestures = value;
}

bool EmbeddedWindow::isScreenKeptOn() const noexcept {
    return false;
}

bool EmbeddedWindow::isVsync() const noexcept {
    return vsync;
}

// The app around it shows the frames, so the choice stays a value that the embedded app reads back.
void EmbeddedWindow::setVsync(bool value) {
    vsync = value;
}

std::optional<float> EmbeddedWindow::getMaxPixelDensity() const noexcept {
    return maxPixelDensity;
}

// The app around it sets the density of the surface, so the cap stays a value that the embedded app reads back.
void EmbeddedWindow::setMaxPixelDensity(std::optional<float> value) {
    requireMaxPixelDensity(value);
    maxPixelDensity = value;
}

TextInput& EmbeddedWindow::getTextInput() noexcept {
    return textInput;
}

bool EmbeddedWindow::hasPointerDevice() const noexcept {
    return true;
}

bool EmbeddedWindow::hasKeyRepeats() const noexcept {
    return true;
}

// The edge of the screen belongs to the app around it.
bool EmbeddedWindow::hasEdgeBack() const noexcept {
    return false;
}

bool EmbeddedWindow::canBeTransparent() const noexcept {
    return true;
}

bool EmbeddedWindow::isTransparent() const noexcept {
    return transparent;
}

void EmbeddedWindow::setTransparent(bool value) {
    transparent = value;
}

bool EmbeddedWindow::isDecorated() const noexcept {
    return false;
}

void EmbeddedWindow::setDecorated(bool) {}

bool EmbeddedWindow::isAlwaysOnTop() const noexcept {
    return false;
}

void EmbeddedWindow::setAlwaysOnTop(bool) {}

bool EmbeddedWindow::isShownInTaskbar() const noexcept {
    return false;
}

void EmbeddedWindow::setShowInTaskbar(bool) {}

bool EmbeddedWindow::isFocusable() const noexcept {
    return true;
}

void EmbeddedWindow::setFocusable(bool) {}

math::Rect2D EmbeddedWindow::getFrame() const {
    return {0.0F, 0.0F, framebuffer.x / pixelDensity, framebuffer.y / pixelDensity};
}

void EmbeddedWindow::setFrame(const math::Rect2D&) {}

Window::Passthrough EmbeddedWindow::getMousePassthrough() const noexcept {
    return Passthrough::Off;
}

void EmbeddedWindow::setMousePassthrough(Passthrough, std::span<const math::Polygon2D::Outline>) {}

void EmbeddedWindow::startDrag() {}

// Fullscreen holds for the surface of the embedded app, which the app around it shows as it chooses, such as its view over the whole window.
void EmbeddedWindow::applyFullscreen(bool value, std::function<void(SystemAnswer answer)> callback) {
    hostRequests.fullscreen = value;
    callback({.state = SystemAnswer::State::Granted});
}

// The surface of an embedded app is no display, so `applyFullscreenTarget` refuses every target with its reason.
void EmbeddedWindow::requireFullscreenTarget(const Fullscreen&) const {}

void EmbeddedWindow::applyFullscreenTarget(const Fullscreen&, std::function<void(SystemAnswer answer)> callback) {
    callback(refuse("An embedded app goes fullscreen only on its own surface, so it names no display and no mode."));
}

// The pointer belongs to the app around it, which hides it over the view of the embedded app on request, while only that app holds the pointer in place or inside its window.
void EmbeddedWindow::applyMouseMode(MouseMode value, MouseModeOptions, std::function<void(SystemAnswer answer)> callback) {
    if (value != MouseMode::Normal && value != MouseMode::Hidden) {
        callback(refuse("An embedded app shows or hides the pointer over its surface, while the app around it holds the pointer in place or inside its window."));
        return;
    }

    hostRequests.mouseMode = value;
    callback({.state = SystemAnswer::State::Granted});
}

void EmbeddedWindow::applyKeepScreenOn(bool value, std::function<void(SystemAnswer answer)> callback) {
    if (!value) {
        callback({.state = SystemAnswer::State::Granted});
        return;
    }

    callback(refuse("The screen belongs to the app around an embedded app, so only that app keeps it on."));
}

// The orientation holds for the surface of the embedded app, which the app around it may turn.
void EmbeddedWindow::applyOrientationLock(Orientation value, std::function<void(SystemAnswer answer)> callback) {
    hostRequests.orientation = value;
    callback({.state = SystemAnswer::State::Granted});
}

void EmbeddedWindow::applyStatusBar(StatusBar) {}

void EmbeddedWindow::applyNavigationBar(bool) {}

void EmbeddedWindow::applyCursor(Cursor value) {
    hostRequests.cursor = value;
}

// The frames of the embedded app follow the frames of the app around it.
void EmbeddedWindow::applyFrameRate(std::optional<int>) {}

// The app plays one frame in each frame of the app around it, so the slower of the two rates is the pace that its clock counts with.
std::optional<int> EmbeddedWindow::pickFrameRate(std::optional<int> asked) const noexcept {
    if (!asked || !hostFrameRate) {
        return asked ? asked : hostFrameRate;
    }

    return std::min(*asked, *hostFrameRate);
}

SystemAnswer EmbeddedWindow::refuse(std::string message) {
    return {.state = SystemAnswer::State::Unsupported, .missing = {}, .message = std::move(message)};
}

} // namespace haylen::platform
