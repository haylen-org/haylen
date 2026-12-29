#include "runtime/android/Activity.hpp"

#include <cstddef>
#include <utility>

#include "platform/SystemStateService.hpp"
#include "runtime/NativeWindow.hpp"
#include "runtime/Process.hpp"
#include "runtime/android/Runtime.hpp"

namespace haylen::platform::android {

Activity::Activity(std::shared_ptr<Jni> value) : jni(std::move(value)) {
    const jclass activity = jni->findClass("dev/haylen/HaylenActivity");
    lockOrientationMethod = jni->findMethod(activity, "lockOrientation", "(I)V");
    setStatusBarMethod = jni->findMethod(activity, "setStatusBar", "(I)V");
    setNavigationBarVisibleMethod = jni->findMethod(activity, "setNavigationBarVisible", "(Z)V");
    setSystemGesturesMethod = jni->findMethod(activity, "setSystemGestures", "(I)V");
    keepScreenOnMethod = jni->findMethod(activity, "keepScreenOn", "(Z)V");
    captureBackMethod = jni->findMethod(activity, "captureBack", "(Z)V");
    developmentServerMethod = jni->findMethod(activity, "developmentServer", "()[B");
    launchArgumentsMethod = jni->findMethod(activity, "launchArguments", "()[[B");
    graphicsApiMethod = jni->findMethod(activity, "graphicsApi", "()[B");
    relaunchingMethod = jni->findMethod(activity, "isRelaunching", "(Landroid/app/Activity;)Z");
}

void Activity::setSafeArea(const math::Insets& insets, float statusBar) {
    const std::scoped_lock lock(mutex);
    safeAreaInsets = insets;
    statusBarHeight.store(statusBar, std::memory_order_release);
}

void Activity::receiveFileDrop(std::vector<std::string> paths, math::Vec2 position) {
    // clang-format off
    static_cast<void>(Process::getCurrent().getCapabilities().get<Runtime>().runOnFrameThread([dropped = std::move(paths), position] {
        Process::getCurrent().getSystemState().reportFileDrop({.paths = dropped, .position = position * NativeWindow::getScale()});
    }));
    // clang-format on
}

math::Insets Activity::toFramebuffer(const math::Insets& value) noexcept {
    const float scale = NativeWindow::getScale();
    return {.left = value.left * scale, .top = value.top * scale, .right = value.right * scale, .bottom = value.bottom * scale};
}

math::Rect2D Activity::toFramebuffer(const math::Rect2D& value) noexcept {
    const float scale = NativeWindow::getScale();
    return {value.x * scale, value.y * scale, value.width * scale, value.height * scale};
}

math::Insets Activity::getSafeAreaInsets() {
    const std::scoped_lock lock(mutex);
    return safeAreaInsets;
}

float Activity::getStatusBarHeight() const noexcept {
    return statusBarHeight.load(std::memory_order_acquire);
}

void Activity::receiveFold(const FoldReport& report) {
    std::optional<Fold> value;
    if (report.present) {
        const math::Rect2D bounds = math::Rect2D::fromMinMax({static_cast<float>(report.left), static_cast<float>(report.top)}, {static_cast<float>(report.right), static_cast<float>(report.bottom)});
        value = Fold{.bounds = bounds, .axis = report.vertical ? Fold::Axis::Vertical : Fold::Axis::Horizontal, .state = report.halfOpened ? Fold::State::HalfOpened : Fold::State::Flat, .separating = report.separating, .occluding = report.occluding};
    }

    const std::scoped_lock lock(mutex);
    fold = value;
}

void Activity::setCutouts(std::span<const std::int32_t> edges) {
    const std::scoped_lock lock(mutex);
    cutouts.clear();
    for (std::size_t index = 0; index + 3 < edges.size(); index += 4) {
        const math::Vec2 min{static_cast<float>(edges[index]), static_cast<float>(edges[index + 1])};
        const math::Vec2 max{static_cast<float>(edges[index + 2]), static_cast<float>(edges[index + 3])};
        cutouts.push_back(math::Rect2D::fromMinMax(min, max));
    }
}

void Activity::getCutouts(std::vector<math::Rect2D>& value) {
    const std::scoped_lock lock(mutex);
    value.assign(cutouts.begin(), cutouts.end());
}

std::optional<Fold> Activity::getFold() {
    const std::scoped_lock lock(mutex);
    return fold;
}

void Activity::setDensity(float value) noexcept {
    density.store(value, std::memory_order_release);
}

float Activity::getDensity() const noexcept {
    return density.load(std::memory_order_acquire);
}

void Activity::setOrientation(Orientation value) noexcept {
    orientation.store(value, std::memory_order_release);
}

Orientation Activity::getOrientation() const noexcept {
    return orientation.load(std::memory_order_acquire);
}

void Activity::setWindowShape(bool free, bool filling) noexcept {
    windowShapeFree.store(free, std::memory_order_release);
    windowFillingScreen.store(filling, std::memory_order_release);
}

bool Activity::isWindowShapeFree() const noexcept {
    return windowShapeFree.load(std::memory_order_acquire);
}

bool Activity::isWindowFillingScreen() const noexcept {
    return windowFillingScreen.load(std::memory_order_acquire);
}

void Activity::setTelevision(bool value) noexcept {
    television.store(value, std::memory_order_release);
}

bool Activity::isTelevision() const noexcept {
    return television.load(std::memory_order_acquire);
}

void Activity::setScreenRound(bool value) noexcept {
    screenRound.store(value, std::memory_order_release);
}

bool Activity::isScreenRound() const noexcept {
    return screenRound.load(std::memory_order_acquire);
}

void Activity::setAmbient(const Ambient& value) {
    const std::scoped_lock lock(mutex);
    ambient = value;
}

Ambient Activity::getAmbient() {
    const std::scoped_lock lock(mutex);
    return ambient;
}

void Activity::endSplashScreen(float fadeOutSeconds) noexcept {
    splashFadeOut.store(fadeOutSeconds, std::memory_order_relaxed);
    framePresented.store(true, std::memory_order_release);
}

float Activity::getSplashFadeOut() const noexcept {
    return splashFadeOut.load(std::memory_order_relaxed);
}

void Activity::holdSplashScreen() noexcept {
    framePresented.store(false, std::memory_order_release);
}

bool Activity::isFramePresented() const noexcept {
    return framePresented.load(std::memory_order_acquire);
}

void Activity::lockOrientation(int value) {
    jni->call(lockOrientationMethod, {{.i = value}});
}

void Activity::setStatusBar(int value) {
    jni->call(setStatusBarMethod, {{.i = value}});
}

void Activity::setNavigationBarVisible(bool value) {
    jni->call(setNavigationBarVisibleMethod, {{.z = Jni::toBoolean(value)}});
}

void Activity::setSystemGestures(int value) {
    jni->call(setSystemGesturesMethod, {{.i = value}});
}

void Activity::keepScreenOn(bool value) {
    jni->call(keepScreenOnMethod, {{.z = Jni::toBoolean(value)}});
}

void Activity::captureBack(bool value) {
    jni->call(captureBackMethod, {{.z = Jni::toBoolean(value)}});
}

std::string Activity::getDevelopmentServer() {
    return jni->callText(developmentServerMethod).value_or(std::string());
}

std::vector<std::string> Activity::getLaunchArguments() {
    return jni->callTexts(launchArgumentsMethod).value_or(std::vector<std::string>());
}

std::string Activity::getGraphicsApi() {
    return jni->callText(graphicsApiMethod).value_or(std::string());
}

bool Activity::isRelaunching(jobject activity) {
    return jni->callBoolean(relaunchingMethod, {{.l = activity}}).value_or(false);
}

} // namespace haylen::platform::android
