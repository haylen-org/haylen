#include "platform/android/AndroidActivity.hpp"

#include <cstddef>
#include <utility>

#include "platform/NativeWindow.hpp"

namespace haylen::platform {

AndroidActivity::AndroidActivity(std::shared_ptr<AndroidJni> value) : jni(std::move(value)) {
    const jclass activity = jni->findClass("dev/haylen/HaylenActivity");
    lockOrientationMethod = jni->findMethod(activity, "lockOrientation", "(I)V");
    setStatusBarMethod = jni->findMethod(activity, "setStatusBar", "(I)V");
    setSystemGesturesMethod = jni->findMethod(activity, "setSystemGestures", "(I)V");
    keepScreenOnMethod = jni->findMethod(activity, "keepScreenOn", "(Z)V");
    captureBackMethod = jni->findMethod(activity, "captureBack", "(Z)V");
    developmentServerMethod = jni->findMethod(activity, "developmentServer", "()[B");
    launchArgumentsMethod = jni->findMethod(activity, "launchArguments", "()[[B");
    relaunchingMethod = jni->findMethod(activity, "isRelaunching", "(Landroid/app/Activity;)Z");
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

math::Rect2D AndroidActivity::toFramebuffer(const math::Rect2D& value) noexcept {
    const float scale = NativeWindow::getScale();
    return {value.x * scale, value.y * scale, value.width * scale, value.height * scale};
}

math::Insets AndroidActivity::getSafeAreaInsets() {
    const std::scoped_lock lock(mutex);
    return safeAreaInsets;
}

float AndroidActivity::getStatusBarHeight() const noexcept {
    return statusBarHeight.load(std::memory_order_acquire);
}

void AndroidActivity::receiveFold(const FoldReport& report) {
    std::optional<Fold> value;
    if (report.present) {
        const math::Rect2D bounds = math::Rect2D::fromMinMax({static_cast<float>(report.left), static_cast<float>(report.top)}, {static_cast<float>(report.right), static_cast<float>(report.bottom)});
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
        cutouts.push_back(math::Rect2D::fromMinMax(min, max));
    }
}

void AndroidActivity::getCutouts(std::vector<math::Rect2D>& value) {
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

float AndroidActivity::getDensity() const noexcept {
    return density.load(std::memory_order_acquire);
}

void AndroidActivity::setOrientation(Orientation value) noexcept {
    orientation.store(value, std::memory_order_release);
}

Orientation AndroidActivity::getOrientation() const noexcept {
    return orientation.load(std::memory_order_acquire);
}

void AndroidActivity::setWindowShape(bool free, bool filling) noexcept {
    windowShapeFree.store(free, std::memory_order_release);
    windowFillingScreen.store(filling, std::memory_order_release);
}

bool AndroidActivity::isWindowShapeFree() const noexcept {
    return windowShapeFree.load(std::memory_order_acquire);
}

bool AndroidActivity::isWindowFillingScreen() const noexcept {
    return windowFillingScreen.load(std::memory_order_acquire);
}

void AndroidActivity::setTelevision(bool value) noexcept {
    television.store(value, std::memory_order_release);
}

bool AndroidActivity::isTelevision() const noexcept {
    return television.load(std::memory_order_acquire);
}

void AndroidActivity::endSplashScreen(float fadeOutSeconds) noexcept {
    splashFadeOut.store(fadeOutSeconds, std::memory_order_relaxed);
    framePresented.store(true, std::memory_order_release);
}

float AndroidActivity::getSplashFadeOut() const noexcept {
    return splashFadeOut.load(std::memory_order_relaxed);
}

void AndroidActivity::holdSplashScreen() noexcept {
    framePresented.store(false, std::memory_order_release);
}

bool AndroidActivity::isFramePresented() const noexcept {
    return framePresented.load(std::memory_order_acquire);
}

void AndroidActivity::lockOrientation(int value) {
    jni->call(lockOrientationMethod, {{.i = value}});
}

void AndroidActivity::setStatusBar(int value) {
    jni->call(setStatusBarMethod, {{.i = value}});
}

void AndroidActivity::setSystemGestures(int value) {
    jni->call(setSystemGesturesMethod, {{.i = value}});
}

void AndroidActivity::keepScreenOn(bool value) {
    jni->call(keepScreenOnMethod, {{.z = AndroidJni::toBoolean(value)}});
}

void AndroidActivity::captureBack(bool value) {
    jni->call(captureBackMethod, {{.z = AndroidJni::toBoolean(value)}});
}

std::string AndroidActivity::getDevelopmentServer() {
    return jni->callText(developmentServerMethod).value_or(std::string());
}

std::vector<std::string> AndroidActivity::getLaunchArguments() {
    return jni->callTexts(launchArgumentsMethod).value_or(std::vector<std::string>());
}

bool AndroidActivity::isRelaunching(jobject activity) {
    return jni->callBoolean(relaunchingMethod, {{.l = activity}}).value_or(false);
}

} // namespace haylen::platform
