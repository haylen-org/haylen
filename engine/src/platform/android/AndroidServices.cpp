#include "platform/android/AndroidServices.hpp"

#include <cstddef>
#include <cstdint>
#include <functional>
#include <span>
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
#include "platform/Process.hpp"
#include "platform/ScreensService.hpp"
#include "platform/SystemDisplaysService.hpp"
#include "platform/SystemFontReader.hpp"
#include "platform/SystemFontsService.hpp"
#include "platform/SystemService.hpp"
#include "platform/TextInputService.hpp"
#include "platform/UserDataService.hpp"
#include "platform/VideoDecodersService.hpp"
#include "platform/android/AndroidAccessibilityTree.hpp"
#include "platform/android/AndroidActivity.hpp"
#include "platform/android/AndroidAssetPackage.hpp"
#include "platform/android/AndroidAssetReader.hpp"
#include "platform/android/AndroidBackgroundAudio.hpp"
#include "platform/android/AndroidBackgroundTime.hpp"
#include "platform/android/AndroidBridge.hpp"
#include "platform/android/AndroidClipboard.hpp"
#include "platform/android/AndroidContext.hpp"
#include "platform/android/AndroidDisplays.hpp"
#include "platform/android/AndroidFonts.hpp"
#include "platform/android/AndroidGamepads.hpp"
#include "platform/android/AndroidJni.hpp"
#include "platform/android/AndroidNetwork.hpp"
#include "platform/android/AndroidOutputs.hpp"
#include "platform/android/AndroidPluginDisplays.hpp"
#include "platform/android/AndroidPlugins.hpp"
#include "platform/android/AndroidPointer.hpp"
#include "platform/android/AndroidRuntime.hpp"
#include "platform/android/AndroidScreens.hpp"
#include "platform/android/AndroidSystem.hpp"
#include "platform/android/AndroidTextInput.hpp"
#include "platform/android/AndroidTurnScreen.hpp"
#include "platform/android/AndroidVideoDecoder.hpp"
#include "platform/android/AndroidWindowService.hpp"
#include "varn/http/HttpClientFailureNote.h"

namespace haylen::platform {

// The capabilities that the calls of the Java side reach go into the process, each one with the Java class of its own that it calls.
void AndroidServices::provide(RuntimePlugin& runtime, JavaVM& vm) {
    CrashReportsService::install(runtime);
    const auto jni = std::make_shared<AndroidJni>(vm);
    const auto activity = std::make_shared<AndroidActivity>(jni);
    const auto context = std::make_shared<AndroidContext>();
    const auto androidDisplays = std::make_shared<AndroidDisplays>();
    const auto androidGamepads = std::make_shared<AndroidGamepads>(jni);
    const auto androidOutputs = std::make_shared<AndroidOutputs>(jni);
    const auto androidTextInput = std::make_shared<AndroidTextInput>(jni);
    const auto androidRuntime = std::make_shared<AndroidRuntime>(AndroidRuntime::Parts{.activity = activity, .displays = androidDisplays, .gamepads = androidGamepads, .outputs = androidOutputs, .textInput = androidTextInput});
    const auto bridge = std::make_shared<AndroidBridge>(jni);
    const auto plugins = std::make_shared<AndroidPlugins>(jni);
    const auto androidScreens = std::make_shared<AndroidScreens>(jni);
    const auto tree = std::make_shared<AndroidAccessibilityTree>(jni);
    const auto androidSystem = std::make_shared<AndroidSystem>(jni);
    const auto androidClipboard = std::make_shared<AndroidClipboard>(jni);
    const auto network = std::make_shared<AndroidNetwork>(jni);
    const auto backgroundTime = std::make_shared<AndroidBackgroundTime>(jni, androidRuntime);
    const auto fonts = std::make_shared<AndroidFonts>();
    runtime.addCapability(jni);
    runtime.addCapability(activity);
    runtime.addCapability(context);
    runtime.addCapability(androidDisplays);
    runtime.addCapability(androidGamepads);
    runtime.addCapability(androidOutputs);
    runtime.addCapability(androidTextInput);
    runtime.addCapability(androidRuntime);
    runtime.addCapability(bridge);
    runtime.addCapability(tree);
    runtime.addCapability(backgroundTime);
    runtime.addCapability(std::make_shared<AndroidPluginDisplays>(androidRuntime, androidOutputs));

    // clang-format off
    const auto system = std::make_shared<SystemService>("android", [androidSystem] { return androidSystem->getInfo(); }, [activity] { return !activity->isTelevision(); }, [] { return true; });
    const auto nativeCalls = std::make_shared<NativeCallsService>(
        [plugins] { return plugins->getIds(); },
        [bridge](std::uint64_t id, std::string_view method, std::string_view paramsJson, std::span<const std::vector<std::byte>> buffers, std::span<const varn::dataview::DataView> views) { bridge->dispatch(id, method, paramsJson, buffers, views); },
        [bridge](std::uint64_t id) { bridge->cancel(id); },
        [plugins](std::string_view reportJson) { plugins->reportError(reportJson); });
    const auto screens = std::make_shared<ScreensService>([androidScreens](const ScreenRequest& request) { androidScreens->open(request); }, [androidScreens](std::uint64_t id) { androidScreens->cancel(id); });
    const auto displays = std::make_shared<SystemDisplaysService>([androidDisplays] { return androidDisplays->getDisplays(); }, [androidDisplays] { return androidDisplays->getWindowDisplayId(); }, &AndroidServices::getWindowFrame);
    const auto clipboard = std::make_shared<ClipboardService>(ClipboardService::Functions{
        .write = [androidClipboard](std::string_view text, const std::function<void(SystemAnswer answer)>& callback) { androidClipboard->write(text, callback); },
        .text = [androidClipboard] { return androidClipboard->getText(); },
        .read = [androidClipboard](const std::function<void(SystemAnswer answer, std::string text)>& callback) { androidClipboard->read(callback); }});
    const auto gamepads = std::make_shared<GamepadsService>(GamepadsService::Functions{
        .poll = [androidGamepads](std::span<input::GamepadState> states) { androidGamepads->poll(states); },
        .motion = &AndroidServices::setGamepadMotion,
        .rumble = [androidGamepads](std::size_t slot, float low, float high, float seconds) { androidGamepads->rumble(slot, low, high, seconds); }});
    const auto outputs = std::make_shared<OutputsService>(OutputsService::Functions{
        .open = [androidOutputs](std::uint32_t number, std::string_view display, const Output::Options& options) { androidOutputs->open(number, display, options); return std::string(); },
        .close = [androidOutputs](std::uint32_t number) { androidOutputs->close(number); },
        .report = [androidOutputs, androidRuntime](std::uint32_t number) { return androidOutputs->getReport(number, androidRuntime->getGraphics()); },
        .prepare = [androidOutputs, androidRuntime](std::uint32_t number, const gpu::Surface& native) { return androidOutputs->prepareProvided(number, native, androidRuntime->getGraphics()); },
        .release = [androidOutputs](std::uint32_t number) { androidOutputs->releaseProvided(number); }});
    const auto accessibility = std::make_shared<AccessibilityService>(
        [tree] { return tree->isWanted(); },
        [tree](const std::shared_ptr<const AccessibilityElements>& elements, const AccessibilityElements::Changes& changes) { tree->update(elements->write(changes)); },
        [tree](std::string_view text, bool interrupt) { tree->announce(text, interrupt); },
        AccessibilityService::LiveRegions::Platform);
    const auto backgroundHolds = std::make_shared<BackgroundHoldsService>(BackgroundHoldsService::Functions{
        .lifetimes = []() -> core::LifetimesService& { return Player::getKernel().getLifetimes(); },
        .begin = [backgroundTime](std::function<void()> expired) { return backgroundTime->begin(std::move(expired)); },
        .end = [backgroundTime] { backgroundTime->end(); },
        .post = [backgroundTime](std::function<void()> task) { backgroundTime->post(std::move(task)); }});
    // clang-format on
    const auto userData = std::make_shared<UserDataService>(&AndroidServices::getUserDataDirectory, nullptr, nullptr);
    const auto textInput = std::make_shared<TextInputService>([androidTextInput]() -> TextInput& { return *androidTextInput; });
    runtime.provide(port::Provision::of(std::make_shared<AndroidWindowService>(activity, androidRuntime, std::make_shared<AndroidPointer>(jni))));
    runtime.provide(port::Provision::of(std::make_shared<DeviceScreenService>(describeScreen(activity))));
    runtime.provide(port::Provision::of(clipboard));
    runtime.provide(port::Provision::of(gamepads));
    runtime.provide(port::Provision::of(textInput));
    runtime.provide(port::Provision::of(outputs));
    runtime.provide(port::Provision::of(system));
    runtime.provide(port::Provision::of(userData));
    runtime.provide(port::Provision::of(displays));
    runtime.provide(port::Provision::of(nativeCalls));
    runtime.provide(port::Provision::of(screens));
    runtime.provide(port::Provision::of(std::make_shared<SystemFontsService>([fonts](char32_t codePoint) { return fonts->find(codePoint); }, &SystemFontReader::read)));
    runtime.provide(port::Provision::of(accessibility));
    runtime.provide(port::Provision::of(std::make_shared<AndroidBackgroundAudio>(jni)));
    runtime.provide(port::Provision::of(backgroundHolds));
    runtime.provide(port::Provision::of(network));
    runtime.provide(port::Provision::of(std::make_shared<AndroidTurnScreen>(jni, activity)));

    // Android 8.1 lacks the media data source that the decoder reads the package through, so it decodes no video.
    if (AndroidVideoDecoder::isAvailable()) {
        runtime.provide(port::Provision::of(std::make_shared<VideoDecodersService>(&AndroidServices::openVideo)));
    }

    // Android drops the packets of a request to the local network while the app does not hold the permission for it, so the HTTP requests that fail say so while the app does not hold it, which is the state of the permission and no guess about the address.
    // clang-format off
    runtime.setPhases({.launch = [network] {
        varn::http::client::FailureNote::install([network](const std::string&) {
            return network->isLocalNetworkAllowed() ? std::string() : std::string("The app does not hold the permission \"android.permission.ACCESS_LOCAL_NETWORK\", so Android blocks a request to the local network until a plugin of the app declares it in the manifest and the person grants it.");
        });
    }, .end = {}});
    // clang-format on
}

// A protected release is a flat folder of manifests and shards, while a development build ships the package with its index.
std::shared_ptr<io::Package> AndroidServices::openBundledPackage() {
    AAssetManager* manager = &Process::getCurrent().getCapabilities().get<AndroidContext>().getAssets();
    const AndroidAssetReader::Handle manifest(AAssetManager_open(manager, ("app/" + std::string(content::ReleasePackage::kAppManifestFile)).c_str(), AASSET_MODE_UNKNOWN), &AAsset_close);
    if (manifest != nullptr) {
        return content::BundledPackage::open(AndroidAssetPackage::openFlat(manager, "app"), content::Bootstrap::find(), [](std::string_view identifier) { return std::make_unique<content::FolderStoreFiles>(getContentStoreDirectory(identifier)); });
    }

    return AndroidAssetPackage::openIndexed(manager, "app");
}

std::filesystem::path AndroidServices::getUserDataDirectory(std::string_view identifier) {
    return Process::getCurrent().getCapabilities().get<AndroidContext>().getFilesFolder() / std::string(identifier);
}

// Downloaded content comes back with a download, so it lives in the folder of the app that Android leaves out of its backups, next to the files folder.
std::filesystem::path AndroidServices::getContentStoreDirectory(std::string_view identifier) {
    return Process::getCurrent().getCapabilities().get<AndroidContext>().getFilesFolder().parent_path() / "no_backup" / (std::string(identifier) + "-content");
}

// The window of the activity fills its display.
math::Rect2D AndroidServices::getWindowFrame() {
    return {0.0F, 0.0F, NativeWindow::getFramebufferSize().x / NativeWindow::getScale(), NativeWindow::getFramebufferSize().y / NativeWindow::getScale()};
}

// clang-format off
DeviceScreenService::Functions AndroidServices::describeScreen(const std::shared_ptr<AndroidActivity>& activity) {
    return {
        .safeArea = [activity] { return AndroidActivity::toFramebuffer(activity->getSafeAreaInsets()); },
        .orientation = [activity] { return activity->getOrientation(); },
        .lockOrientation = [activity](Orientation value, std::function<void(SystemAnswer answer)> callback) { lockOrientation(*activity, value, callback); },
        .statusBar = [activity](Window::StatusBar value) { activity->setStatusBar(static_cast<int>(value)); },
        .statusBarHeight = [activity] { return activity->getStatusBarHeight() * NativeWindow::getScale(); },
        .systemGestures = [activity](Window::SystemGestures value) { activity->setSystemGestures(static_cast<int>(value)); },
        .fold = [activity] { return getFold(*activity); },
        .cutouts = [activity](std::vector<math::Rect2D>& cutouts) { getCutouts(*activity, cutouts); }};
}
// clang-format on

// The activity takes the orientation that the app asks for, except on a large screen where Android turns and resizes the window whatever the app asks, and the screen of a TV stays in landscape.
void AndroidServices::lockOrientation(AndroidActivity& activity, Orientation value, const std::function<void(SystemAnswer answer)>& callback) {
    if (activity.isTelevision()) {
        callback({.state = SystemAnswer::State::Unsupported, .message = "The screen of a TV stays in landscape, so it takes no lock of its orientation."});
        return;
    }

    if (value != Orientation::Any && activity.isWindowShapeFree()) {
        callback({.state = SystemAnswer::State::Unsupported, .message = "Android turns and resizes the window of an app on a large screen with the device and the person, so it ignores a lock of its orientation."});
        return;
    }

    activity.lockOrientation(static_cast<int>(value));
    callback({.state = SystemAnswer::State::Granted});
}

std::optional<Fold> AndroidServices::getFold(AndroidActivity& activity) {
    std::optional<Fold> fold = activity.getFold();
    if (fold) {
        fold->bounds = AndroidActivity::toFramebuffer(fold->bounds);
    }

    return fold;
}

void AndroidServices::getCutouts(AndroidActivity& activity, std::vector<math::Rect2D>& cutouts) {
    activity.getCutouts(cutouts);

    for (math::Rect2D& cutout : cutouts) {
        cutout = AndroidActivity::toFramebuffer(cutout);
    }
}

std::unique_ptr<NativeVideoDecoder> AndroidServices::openVideo(std::shared_ptr<io::PackageReader> file, std::string_view path) {
    return std::make_unique<AndroidVideoDecoder>(std::move(file), path);
}

// The engine reads the sticks and buttons of controllers on Android from their input events, which carry none of their motion sensors.
void AndroidServices::setGamepadMotion(input::GamepadMotion::Sensors) {}

} // namespace haylen::platform
