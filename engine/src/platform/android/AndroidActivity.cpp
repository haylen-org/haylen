#include "platform/android/AndroidActivity.hpp"

#include <cstddef>

#include "platform/NativeWindow.hpp"

namespace haylen::platform {

std::mutex& AndroidActivity::mutex = *new std::mutex();
math::Insets AndroidActivity::safeAreaInsets{};
std::optional<Fold> AndroidActivity::fold;
std::vector<math::Rect>& AndroidActivity::cutouts = *new std::vector<math::Rect>();
std::atomic<bool> AndroidActivity::framePresented = false;
std::atomic<float> AndroidActivity::splashFadeOut = 0.0F;
std::atomic<bool> AndroidActivity::television = false;
std::atomic<bool> AndroidActivity::windowShapeFree = false;
std::atomic<bool> AndroidActivity::windowFillingScreen = true;
std::atomic<float> AndroidActivity::density = 1.0F;
std::atomic<float> AndroidActivity::statusBarHeight = 0.0F;
std::atomic<Orientation> AndroidActivity::orientation = Orientation::Landscape;

const GameActivity& AndroidActivity::getNative() {
    return *static_cast<const GameActivity*>(NativeWindow::getActivity());
}

void AndroidActivity::setSafeArea(const math::Insets& insets, float statusBar) {
    const std::scoped_lock lock(mutex);
    safeAreaInsets = insets;
    statusBarHeight.store(statusBar, std::memory_order_release);
}

math::Insets AndroidActivity::toFramebuffer(const math::Insets& value) noexcept {
    const float scale = NativeWindow::getScale();
    return {.left = value.left * scale, .top = value.top * scale, .right = value.right * scale, .bottom = value.bottom * scale};
}

math::Rect AndroidActivity::toFramebuffer(const math::Rect& value) noexcept {
    const float scale = NativeWindow::getScale();
    return {value.x * scale, value.y * scale, value.width * scale, value.height * scale};
}

math::Insets AndroidActivity::getSafeAreaInsets() {
    const std::scoped_lock lock(mutex);
    return safeAreaInsets;
}

float AndroidActivity::getStatusBarHeight() noexcept {
    return statusBarHeight.load(std::memory_order_acquire);
}

void AndroidActivity::receiveFold(const FoldReport& report) {
    std::optional<Fold> value;
    if (report.present) {
        const math::Rect bounds = math::Rect::fromMinMax({static_cast<float>(report.left), static_cast<float>(report.top)}, {static_cast<float>(report.right), static_cast<float>(report.bottom)});
        value = Fold{.bounds = bounds, .axis = report.vertical ? Fold::Axis::Vertical : Fold::Axis::Horizontal, .state = report.halfOpened ? Fold::State::HalfOpened : Fold::State::Flat, .separating = report.separating, .occluding = report.occluding};
    }

    const std::scoped_lock lock(mutex);
    fold = value;
}

void AndroidActivity::setCutouts(std::span<const std::int32_t> edges) {
    const std::scoped_lock lock(mutex);
    cutouts.clear();
    for (std::size_t index = 0; index + 3 < edges.size(); index += 4) {
        const math::Vec2 min{static_cast<float>(edges[index]), static_cast<float>(edges[index + 1])};
        const math::Vec2 max{static_cast<float>(edges[index + 2]), static_cast<float>(edges[index + 3])};
        cutouts.push_back(math::Rect::fromMinMax(min, max));
    }
}

void AndroidActivity::getCutouts(std::vector<math::Rect>& value) {
    const std::scoped_lock lock(mutex);
    value.assign(cutouts.begin(), cutouts.end());
}

std::optional<Fold> AndroidActivity::getFold() {
    const std::scoped_lock lock(mutex);
    return fold;
}

void AndroidActivity::setDensity(float value) noexcept {
    density.store(value, std::memory_order_release);
}

float AndroidActivity::getDensity() noexcept {
    return density.load(std::memory_order_acquire);
}

void AndroidActivity::setOrientation(Orientation value) noexcept {
    orientation.store(value, std::memory_order_release);
}

Orientation AndroidActivity::getOrientation() noexcept {
    return orientation.load(std::memory_order_acquire);
}

void AndroidActivity::setWindowShape(bool free, bool filling) noexcept {
    windowShapeFree.store(free, std::memory_order_release);
    windowFillingScreen.store(filling, std::memory_order_release);
}

bool AndroidActivity::isWindowShapeFree() noexcept {
    return windowShapeFree.load(std::memory_order_acquire);
}

bool AndroidActivity::isWindowFillingScreen() noexcept {
    return windowFillingScreen.load(std::memory_order_acquire);
}

void AndroidActivity::setTelevision(bool value) noexcept {
    television.store(value, std::memory_order_release);
}

bool AndroidActivity::isTelevision() noexcept {
    return television.load(std::memory_order_acquire);
}

void AndroidActivity::endSplashScreen(float fadeOutSeconds) noexcept {
    splashFadeOut.store(fadeOutSeconds, std::memory_order_relaxed);
    framePresented.store(true, std::memory_order_release);
}

float AndroidActivity::getSplashFadeOut() noexcept {
    return splashFadeOut.load(std::memory_order_relaxed);
}

void AndroidActivity::holdSplashScreen() noexcept {
    framePresented.store(false, std::memory_order_release);
}

bool AndroidActivity::isFramePresented() noexcept {
    return framePresented.load(std::memory_order_acquire);
}

} // namespace haylen::platform
