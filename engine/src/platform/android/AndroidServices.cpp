#include "platform/android/AndroidServices.hpp"

#include <cstdint>
#include <string>
#include <utility>

#include "content/FolderStoreFiles.hpp"
#include "content/ReleasePackage.hpp"
#include "core/kernel/LifetimesService.hpp"
#include "haylen/content/Bootstrap.hpp"
#include "haylen/content/BundledPackage.hpp"
#include "haylen/core/Kernel.hpp"
#include "haylen/io/Package.hpp"
#include "platform/AccessibilityService.hpp"
#include "platform/BackgroundHoldsService.hpp"
#include "platform/ClipboardService.hpp"
#include "platform/CrashReportsService.hpp"
#include "platform/DeviceScreenService.hpp"
#include "platform/GamepadsService.hpp"
#include "platform/NativeCallsService.hpp"
#include "platform/NativeWindow.hpp"
#include "platform/OutputsService.hpp"
#include "platform/Player.hpp"
#include "platform/ScreensService.hpp"
#include "platform/SystemDisplaysService.hpp"
#include "platform/SystemFontReader.hpp"
#include "platform/SystemFontsService.hpp"
#include "platform/SystemService.hpp"
#include "platform/TextInputService.hpp"
#include "platform/UserDataService.hpp"
#include "platform/VideoDecodersService.hpp"
#include "platform/android/AndroidActivity.hpp"
#include "platform/android/AndroidAssetPackage.hpp"
#include "platform/android/AndroidAssetReader.hpp"
#include "platform/android/AndroidBackgroundAudio.hpp"
#include "platform/android/AndroidBackgroundTime.hpp"
#include "platform/android/AndroidContext.hpp"
#include "platform/android/AndroidDeviceInfo.hpp"
#include "platform/android/AndroidDisplays.hpp"
#include "platform/android/AndroidFonts.hpp"
#include "platform/android/AndroidGamepads.hpp"
#include "platform/android/AndroidNetwork.hpp"
#include "platform/android/AndroidOutputs.hpp"
#include "platform/android/AndroidRuntime.hpp"
#include "platform/android/AndroidTextInput.hpp"
#include "platform/android/AndroidTurnScreen.hpp"
#include "platform/android/AndroidVideoDecoder.hpp"
#include "platform/android/AndroidWindowService.hpp"
#include "platform/android/JavaBridge.hpp"
#include "varn/http/HttpClientFailureNote.h"

namespace haylen::platform {

void AndroidServices::provide(RuntimePlugin& runtime) {
    CrashReportsService::install(runtime);
    // clang-format off
    const auto system = std::make_shared<SystemService>("android", &AndroidServices::getSystemInfo, [] { return !AndroidActivity::isTelevision(); }, [] { return true; });
    // clang-format on
    const auto userData = std::make_shared<UserDataService>(&AndroidServices::getUserDataDirectory, nullptr, nullptr);
    const auto nativeCalls = std::make_shared<NativeCallsService>(&JavaBridge::getPlugins, &JavaBridge::dispatch, &JavaBridge::cancel, &JavaBridge::reportError);
    const auto screens = std::make_shared<ScreensService>(&JavaBridge::openScreen, &JavaBridge::cancelScreen);
    const auto displays = std::make_shared<SystemDisplaysService>(&AndroidDisplays::getDisplays, &AndroidDisplays::getWindowDisplayId, &AndroidServices::getWindowFrame);
    const auto deviceScreen = std::make_shared<DeviceScreenService>(DeviceScreenService::Functions{.safeArea = &AndroidServices::getSafeAreaInsets, .orientation = &AndroidServices::getOrientation, .lockOrientation = &AndroidServices::lockOrientation, .statusBar = &AndroidServices::setStatusBar, .statusBarHeight = &AndroidServices::getStatusBarHeight, .systemGestures = &AndroidServices::setSystemGestures, .fold = &AndroidServices::getFold, .cutouts = &AndroidServices::getCutouts});
    const auto clipboard = std::make_shared<ClipboardService>(ClipboardService::Functions{.write = &AndroidServices::writeClipboard, .text = &JavaBridge::getClipboard, .read = &AndroidServices::readClipboard});
    const auto gamepads = std::make_shared<GamepadsService>(GamepadsService::Functions{.poll = &AndroidGamepads::poll, .motion = &AndroidServices::setGamepadMotion, .rumble = &AndroidGamepads::rumble});
    const auto androidTextInput = std::make_shared<AndroidTextInput>();
    AndroidRuntime::get().setTextInput(androidTextInput);
    const auto textInput = std::make_shared<TextInputService>([androidTextInput]() -> TextInput& { return *androidTextInput; });
    const auto outputs = std::make_shared<OutputsService>(OutputsService::Functions{.open = &AndroidServices::openOutput, .close = &AndroidOutputs::close, .report = &AndroidServices::getOutputReport, .prepare = &AndroidServices::prepareOutput, .release = &AndroidOutputs::releaseProvided});
    runtime.provide(port::Provision::of(std::make_shared<AndroidWindowService>()));
    runtime.provide(port::Provision::of(deviceScreen));
    runtime.provide(port::Provision::of(clipboard));
    runtime.provide(port::Provision::of(gamepads));
    runtime.provide(port::Provision::of(textInput));
    runtime.provide(port::Provision::of(outputs));
    runtime.provide(port::Provision::of(system));
    runtime.provide(port::Provision::of(userData));
    runtime.provide(port::Provision::of(displays));
    runtime.provide(port::Provision::of(nativeCalls));
    runtime.provide(port::Provision::of(screens));
    runtime.provide(port::Provision::of(std::make_shared<SystemFontsService>(&AndroidFonts::find, &SystemFontReader::read)));
    runtime.provide(port::Provision::of(std::make_shared<AccessibilityService>(&AndroidServices::isTreeWanted, &AndroidServices::showTree, &AndroidServices::announce, AccessibilityService::LiveRegions::Platform)));
    runtime.provide(port::Provision::of(std::make_shared<AndroidBackgroundAudio>()));
    runtime.provide(port::Provision::of(std::make_shared<BackgroundHoldsService>(BackgroundHoldsService::Functions{.lifetimes = []() -> core::LifetimesService& { return Player::getKernel().getLifetimes(); }, .begin = &AndroidBackgroundTime::begin, .end = &AndroidBackgroundTime::end, .post = &AndroidBackgroundTime::post})));
    runtime.provide(port::Provision::of(std::make_shared<AndroidNetwork>()));
    runtime.provide(port::Provision::of(std::make_shared<AndroidTurnScreen>()));

    // Android 8.1 lacks the media data source that the decoder reads the package through, so it decodes no video.
    if (AndroidVideoDecoder::isAvailable()) {
        runtime.provide(port::Provision::of(std::make_shared<VideoDecodersService>(&AndroidServices::openVideo)));
    }

    runtime.setPhases({.launch = &AndroidServices::launchPlatform, .end = {}});
}

// Android drops the packets of a request to the local network while the app does not hold the permission for it, so the HTTP requests that fail say so while the app does not hold it, which is the state of the permission and no guess about the address.
void AndroidServices::launchPlatform() {
    // clang-format off
    varn::http::client::FailureNote::install([](const std::string&) {
        return JavaBridge::isLocalNetworkAllowed() ? std::string() : std::string("The app does not hold the permission \"android.permission.ACCESS_LOCAL_NETWORK\", so Android blocks a request to the local network until a plugin of the app declares it in the manifest and the person grants it.");
    });
    // clang-format on
}

// A protected release is a flat folder of manifests and shards, while a development build ships the package with its index.
std::shared_ptr<io::Package> AndroidServices::openBundledPackage() {
    AAssetManager* manager = &AndroidContext::getAssets();
    const AndroidAssetReader::Handle manifest(AAssetManager_open(manager, ("app/" + std::string(content::ReleasePackage::kAppManifestFile)).c_str(), AASSET_MODE_UNKNOWN), &AAsset_close);
    if (manifest != nullptr) {
        return content::BundledPackage::open(AndroidAssetPackage::openFlat(manager, "app"), content::Bootstrap::find(), [](std::string_view identifier) { return std::make_unique<content::FolderStoreFiles>(getContentStoreDirectory(identifier)); });
    }

    return AndroidAssetPackage::openIndexed(manager, "app");
}

std::filesystem::path AndroidServices::getUserDataDirectory(std::string_view identifier) {
    return AndroidContext::getFilesFolder() / std::string(identifier);
}

// Downloaded content comes back with a download, so it lives in the folder of the app that Android leaves out of its backups, next to the files folder.
std::filesystem::path AndroidServices::getContentStoreDirectory(std::string_view identifier) {
    return AndroidContext::getFilesFolder().parent_path() / "no_backup" / (std::string(identifier) + "-content");
}

// The window of the activity fills its display.
math::Rect AndroidServices::getWindowFrame() {
    return {0.0F, 0.0F, NativeWindow::getFramebufferSize().x / NativeWindow::getScale(), NativeWindow::getFramebufferSize().y / NativeWindow::getScale()};
}

math::Insets AndroidServices::getSafeAreaInsets() {
    return AndroidActivity::toFramebuffer(AndroidActivity::getSafeAreaInsets());
}

Orientation AndroidServices::getOrientation() {
    return AndroidActivity::getOrientation();
}

// The activity takes the orientation that the app asks for, except on a large screen where Android turns and resizes the window whatever the app asks, and the screen of a TV stays in landscape.
void AndroidServices::lockOrientation(Orientation value, std::function<void(SystemAnswer answer)> callback) {
    if (AndroidActivity::isTelevision()) {
        callback({.state = SystemAnswer::State::Unsupported, .message = "The screen of a TV stays in landscape, so it takes no lock of its orientation."});
        return;
    }

    if (value != Orientation::Any && AndroidActivity::isWindowShapeFree()) {
        callback({.state = SystemAnswer::State::Unsupported, .message = "Android turns and resizes the window of an app on a large screen with the device and the person, so it ignores a lock of its orientation."});
        return;
    }

    JavaBridge::lockOrientation(static_cast<int>(value));
    callback({.state = SystemAnswer::State::Granted});
}

void AndroidServices::setStatusBar(Window::StatusBar value) {
    JavaBridge::setStatusBar(static_cast<int>(value));
}

void AndroidServices::setSystemGestures(Window::SystemGestures value) {
    JavaBridge::setSystemGestures(static_cast<int>(value));
}

float AndroidServices::getStatusBarHeight() {
    return AndroidActivity::getStatusBarHeight() * NativeWindow::getScale();
}

std::optional<Fold> AndroidServices::getFold() {
    std::optional<Fold> fold = AndroidActivity::getFold();
    if (fold) {
        fold->bounds = AndroidActivity::toFramebuffer(fold->bounds);
    }

    return fold;
}

void AndroidServices::getCutouts(std::vector<math::Rect>& cutouts) {
    AndroidActivity::getCutouts(cutouts);

    for (math::Rect& cutout : cutouts) {
        cutout = AndroidActivity::toFramebuffer(cutout);
    }
}

SystemInfo AndroidServices::getSystemInfo() {
    return AndroidDeviceInfo::toSystemInfo(JavaBridge::getSystemInfo());
}

bool AndroidServices::isTreeWanted() noexcept {
    return JavaBridge::isAccessibilityWanted();
}

void AndroidServices::showTree(const std::shared_ptr<const AccessibilityElements>& elements, const AccessibilityElements::Changes& changes) {
    JavaBridge::updateAccessibility(elements->write(changes));
}

void AndroidServices::announce(std::string_view text, bool interrupt) {
    JavaBridge::announce(text, interrupt);
}

std::unique_ptr<NativeVideoDecoder> AndroidServices::openVideo(std::shared_ptr<io::PackageReader> file, std::string_view path) {
    return std::make_unique<AndroidVideoDecoder>(std::move(file), path);
}

void AndroidServices::writeClipboard(std::string_view text, const std::function<void(SystemAnswer answer)>& callback) {
    callback(JavaBridge::setClipboard(text));
}

// Android gives the clipboard to the app that has the focus without a prompt, and tells the person with a notice that the app pasted.
void AndroidServices::readClipboard(const std::function<void(SystemAnswer answer, std::string text)>& callback) {
    callback({.state = SystemAnswer::State::Granted}, JavaBridge::getClipboard());
}

// The engine reads the sticks and buttons of controllers on Android from their input events, which carry none of their motion sensors.
void AndroidServices::setGamepadMotion(input::GamepadMotion::Sensors) {}

// The activity shows an output in a presentation of the display manager, which tells whether it opened once it did.
std::string AndroidServices::openOutput(std::uint32_t number, std::string_view display, const Output::Options& options) {
    AndroidOutputs::open(number, display, options);
    return {};
}

OutputReport AndroidServices::getOutputReport(std::uint32_t number) {
    return AndroidOutputs::getReport(number, AndroidRuntime::get().getGraphics());
}

gpu::Surface AndroidServices::prepareOutput(std::uint32_t number, const gpu::Surface& native) {
    return AndroidOutputs::prepareProvided(number, native, AndroidRuntime::get().getGraphics());
}

} // namespace haylen::platform
