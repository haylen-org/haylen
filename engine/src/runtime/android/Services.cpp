#include "runtime/android/Services.hpp"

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
#include "platform/BackgroundHoldsService.hpp"
#include "platform/ClipboardService.hpp"
#include "platform/DeviceScreenService.hpp"
#include "platform/GamepadsService.hpp"
#include "platform/MainThreadService.hpp"
#include "platform/NativeCallsService.hpp"
#include "platform/NativeHandlesService.hpp"
#include "platform/OutputsService.hpp"
#include "platform/ScreensService.hpp"
#include "platform/SystemDisplaysService.hpp"
#include "platform/SystemService.hpp"
#include "platform/SystemVideoDecodersService.hpp"
#include "platform/TextInputService.hpp"
#include "runtime/AccessibilityService.hpp"
#include "runtime/CrashReportsService.hpp"
#include "runtime/NativeWindow.hpp"
#include "runtime/Player.hpp"
#include "runtime/Process.hpp"
#include "runtime/SharedContainerService.hpp"
#include "runtime/SystemFontReader.hpp"
#include "runtime/SystemFontsService.hpp"
#include "runtime/UserDataService.hpp"
#include "runtime/android/AccessibilityTree.hpp"
#include "runtime/android/Activity.hpp"
#include "runtime/android/AssetPackage.hpp"
#include "runtime/android/AssetReader.hpp"
#include "runtime/android/AudioRoute.hpp"
#include "runtime/android/AudioSession.hpp"
#include "runtime/android/BackgroundAudio.hpp"
#include "runtime/android/BackgroundTime.hpp"
#include "runtime/android/Bridge.hpp"
#include "runtime/android/Clipboard.hpp"
#include "runtime/android/Context.hpp"
#include "runtime/android/Displays.hpp"
#include "runtime/android/Fonts.hpp"
#include "runtime/android/Formatter.hpp"
#include "runtime/android/FrameReleases.hpp"
#include "runtime/android/FrameTransactions.hpp"
#include "runtime/android/Gamepads.hpp"
#include "runtime/android/Jni.hpp"
#include "runtime/android/MainThread.hpp"
#include "runtime/android/NativeViews.hpp"
#include "runtime/android/Network.hpp"
#include "runtime/android/OpenXr.hpp"
#include "runtime/android/Outputs.hpp"
#include "runtime/android/PluginBackgroundTasks.hpp"
#include "runtime/android/PluginDisplays.hpp"
#include "runtime/android/Plugins.hpp"
#include "runtime/android/Pointer.hpp"
#include "runtime/android/Runtime.hpp"
#include "runtime/android/Screens.hpp"
#include "runtime/android/System.hpp"
#include "runtime/android/TextInput.hpp"
#include "runtime/android/TurnScreen.hpp"
#include "runtime/android/VideoDecoder.hpp"
#include "runtime/android/WindowService.hpp"
#include "runtime/openxr/Runtime.hpp"
#include "varn/http/HttpClientFailureNote.h"

namespace haylen::platform::android {

// The capabilities that the calls of the Java side reach go into the process, each one with the Java class of its own that it calls.
void Services::provide(RuntimePlugin& runtime, JavaVM& vm) {
    CrashReportsService::install(runtime);
    const auto jni = std::make_shared<Jni>(vm);
    const auto activity = std::make_shared<Activity>(jni);
    const auto context = std::make_shared<Context>();
    const auto androidDisplays = std::make_shared<Displays>();
    const auto androidGamepads = std::make_shared<Gamepads>(jni);
    const auto androidOutputs = std::make_shared<Outputs>(jni);
    const auto androidTextInput = std::make_shared<TextInput>(jni);
    const auto plugins = std::make_shared<Plugins>(jni);
    const auto transactions = std::make_shared<FrameTransactions>(jni);
    const auto androidRuntime = std::make_shared<Runtime>(Runtime::Parts{.activity = activity, .displays = androidDisplays, .gamepads = androidGamepads, .outputs = androidOutputs, .textInput = androidTextInput, .plugins = plugins, .transactions = transactions});
    const auto bridge = std::make_shared<Bridge>(jni);
    const auto androidScreens = std::make_shared<Screens>(jni);
    const auto tree = std::make_shared<AccessibilityTree>(jni);
    const auto nativeViews = std::make_shared<NativeViews>(jni, androidRuntime);
    const auto androidSystem = std::make_shared<System>(jni);
    const auto androidClipboard = std::make_shared<Clipboard>(jni);
    const auto frameReleases = std::make_shared<FrameReleases>(jni);
    const auto network = std::make_shared<Network>(jni);
    const auto backgroundTime = std::make_shared<BackgroundTime>(jni, androidRuntime);
    const auto fonts = std::make_shared<Fonts>();
    const auto mainThread = std::make_shared<MainThread>(jni);
    runtime.addCapability(jni);
    runtime.addCapability(frameReleases);
    runtime.addCapability(activity);
    runtime.addCapability(context);
    runtime.addCapability(androidDisplays);
    runtime.addCapability(androidGamepads);
    runtime.addCapability(androidOutputs);
    runtime.addCapability(androidTextInput);
    runtime.addCapability(androidRuntime);
    runtime.addCapability(bridge);
    runtime.addCapability(tree);
    runtime.addCapability(nativeViews);
    runtime.addCapability(backgroundTime);
    runtime.addCapability(std::make_shared<PluginDisplays>(androidRuntime, androidOutputs));
    runtime.addCapability(std::make_shared<PluginBackgroundTasks>(jni));
    openxr::Runtime::provide(runtime, OpenXr::makePlatform(std::make_shared<OpenXr>(vm, jni, androidRuntime)));

    // clang-format off
    const auto system = std::make_shared<SystemService>("android", [androidSystem] { return androidSystem->getInfo(); }, [activity] { return !activity->isTelevision(); }, [] { return true; }, [] { return false; });
    const auto nativeCalls = std::make_shared<NativeCallsService>(
        [plugins] { return plugins->getIds(); },
        [bridge](std::uint64_t id, std::string_view method, std::string_view paramsJson, std::span<const std::vector<std::byte>> buffers, std::span<const varn::dataview::DataView> views) { bridge->dispatch(id, method, paramsJson, buffers, views); },
        [bridge](std::uint64_t id) { bridge->cancel(id); },
        [bridge](std::string_view event, std::string_view payloadJson) { bridge->deliver(event, payloadJson); },
        nullptr);
    const auto screens = std::make_shared<ScreensService>([androidScreens](const ScreenRequest& request) { androidScreens->open(request); }, [androidScreens](std::uint64_t id) { androidScreens->cancel(id); });
    const auto displays = std::make_shared<SystemDisplaysService>([androidDisplays] { return androidDisplays->getDisplays(); }, [androidDisplays] { return androidDisplays->getWindowDisplayId(); }, &Services::getWindowFrame);
    const auto clipboard = std::make_shared<ClipboardService>(ClipboardService::Functions{
        .write = [androidClipboard](std::string_view text, const std::function<void(SystemAnswer answer)>& callback) { androidClipboard->write(text, callback); },
        .text = [androidClipboard] { return androidClipboard->getText(); },
        .read = [androidClipboard](const std::function<void(SystemAnswer answer, std::string text)>& callback) { androidClipboard->read(callback); }});
    const auto gamepads = std::make_shared<GamepadsService>(GamepadsService::Functions{
        .poll = [androidGamepads](std::span<input::GamepadState> states) { androidGamepads->poll(states); },
        .motion = &Services::setGamepadMotion,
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
        AccessibilityService::LiveRegions::Platform,
        AccessibilityService::OutputTrees{
            .wanted = [tree](std::uint32_t) { return tree->isOutputsWanted(); },
            .show = [tree](std::uint32_t output, const std::shared_ptr<const AccessibilityElements>& elements, const AccessibilityElements::Changes& changes) { tree->updateOutput(output, elements->write(changes)); }});
    const auto backgroundHolds = std::make_shared<BackgroundHoldsService>(BackgroundHoldsService::Functions{
        .lifetimes = []() -> core::LifetimesService& { return Player::getKernel().getLifetimes(); },
        .begin = [backgroundTime](std::function<void()> expired) { return backgroundTime->begin(std::move(expired)); },
        .end = [backgroundTime] { backgroundTime->end(); },
        .post = [backgroundTime](std::function<void()> task) { backgroundTime->post(std::move(task)); }});
    // clang-format on
    const auto userData = std::make_shared<UserDataService>(UserDataService::Functions{.directory = &Services::getUserDataDirectory, .cacheDirectory = &Services::getCacheDirectory});
    const auto textInput = std::make_shared<TextInputService>([androidTextInput]() -> platform::TextInput& { return *androidTextInput; });
    runtime.provide(port::Provision::of(std::make_shared<WindowService>(activity, androidRuntime, std::make_shared<Pointer>(jni))));
    runtime.provide(port::Provision::of(std::make_shared<DeviceScreenService>(describeScreen(activity))));
    // clang-format off
    runtime.provide(port::Provision::of(std::make_shared<NativeHandlesService>([androidRuntime, &vm]() -> NativeHandlesClient::Handles {
        const jobject javaActivity = androidRuntime->getJavaActivity();
        if (javaActivity == nullptr) {
            return {.system = NativeHandlesClient::System::None, .javaVm = reinterpret_cast<std::uint64_t>(&vm)};
        }

        return {.system = NativeHandlesClient::System::Android, .window = reinterpret_cast<std::uint64_t>(NativeWindow::getHandle()), .activity = reinterpret_cast<std::uint64_t>(javaActivity), .javaVm = reinterpret_cast<std::uint64_t>(&vm)};
    })));
    runtime.provide(port::Provision::of(std::make_shared<MainThreadService>(MainThreadService::Functions{
        .lifetimes = []() -> core::LifetimesService& { return Player::getKernel().getLifetimes(); },
        .dispatch = [mainThread](std::function<void()> task) { mainThread->dispatch(std::move(task)); },
        .post = [androidRuntime](std::function<void()> task) { static_cast<void>(androidRuntime->runOnFrameThread(std::move(task))); },
        .frameOnMain = false})));
    // clang-format on
    runtime.provide(port::Provision::of(clipboard));
    runtime.provide(port::Provision::of(gamepads));
    runtime.provide(port::Provision::of(textInput));
    runtime.provide(port::Provision::of(outputs));
    runtime.provide(port::Provision::of(system));
    runtime.provide(port::Provision::of(userData));
    runtime.provide(port::Provision::of(std::make_shared<SharedContainerService>(&Services::getAppGroupFolder)));
    runtime.provide(port::Provision::of(displays));
    runtime.provide(port::Provision::of(nativeCalls));
    runtime.provide(port::Provision::of(screens));
    runtime.provide(port::Provision::of(std::make_shared<SystemFontsService>([fonts](char32_t codePoint) { return fonts->find(codePoint); }, &SystemFontReader::read)));
    runtime.provide(port::Provision::of(std::make_shared<Formatter>(jni)));
    runtime.provide(port::Provision::of(accessibility));
    runtime.provide(port::Provision::of(nativeViews));
    runtime.provide(port::Provision::of(std::make_shared<AudioRoute>(jni)));
    runtime.provide(port::Provision::of(std::make_shared<AudioSession>(jni, mainThread, androidRuntime)));
    runtime.provide(port::Provision::of(std::make_shared<BackgroundAudio>(jni)));
    runtime.provide(port::Provision::of(backgroundHolds));
    runtime.provide(port::Provision::of(network));
    runtime.provide(port::Provision::of(std::make_shared<TurnScreen>(jni, activity)));

    // Android 8.1 lacks the media data source that the decoder reads the package through, so it decodes no video.
    if (VideoDecoder::isAvailable()) {
        runtime.provide(port::Provision::of(std::make_shared<SystemVideoDecodersService>(&Services::openVideo)));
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
std::shared_ptr<io::Package> Services::openBundledPackage() {
    AAssetManager* manager = &Process::getCurrent().getCapabilities().get<Context>().getAssets();
    const AssetReader::Handle manifest(AAssetManager_open(manager, ("app/" + std::string(content::ReleasePackage::kAppManifestFile)).c_str(), AASSET_MODE_UNKNOWN), &AAsset_close);
    if (manifest != nullptr) {
        return content::BundledPackage::open(AssetPackage::openFlat(manager, "app"), content::Bootstrap::find(), [](std::string_view identifier) { return std::make_unique<content::FolderStoreFiles>(getContentStoreDirectory(identifier)); });
    }

    return AssetPackage::openIndexed(manager, "app");
}

std::shared_ptr<io::Package> Services::openNotices() {
    return AssetPackage::openFlat(&Process::getCurrent().getCapabilities().get<Context>().getAssets(), "licenses");
}

std::filesystem::path Services::getUserDataDirectory(std::string_view identifier) {
    return Process::getCurrent().getCapabilities().get<Context>().getFilesFolder() / std::string(identifier);
}

// The folder of the caches lies next to the files folder, and Android deletes from it when the storage runs low.
std::filesystem::path Services::getCacheDirectory(std::string_view identifier) {
    return Process::getCurrent().getCapabilities().get<Context>().getFilesFolder().parent_path() / "cache" / std::string(identifier);
}

// Android shares the files of an app only with the extensions and services of the same app, such as its widgets, so the groups live in the folder `app_groups` of the app, which `Context.getDir("groups")` of its Java side names too.
std::filesystem::path Services::getAppGroupFolder(std::string_view group) {
    return Process::getCurrent().getCapabilities().get<Context>().getFilesFolder().parent_path() / "app_groups" / std::string(group);
}

// Downloaded content comes back with a download, so it lives in the folder of the app that Android leaves out of its backups, next to the files folder.
std::filesystem::path Services::getContentStoreDirectory(std::string_view identifier) {
    return Process::getCurrent().getCapabilities().get<Context>().getFilesFolder().parent_path() / "no_backup" / (std::string(identifier) + "-content");
}

// The window of the activity fills its display.
math::Rect2D Services::getWindowFrame() {
    return {0.0F, 0.0F, NativeWindow::getFramebufferSize().x / NativeWindow::getScale(), NativeWindow::getFramebufferSize().y / NativeWindow::getScale()};
}

// clang-format off
DeviceScreenService::Functions Services::describeScreen(const std::shared_ptr<Activity>& activity) {
    return {
        .safeArea = [activity] { return Activity::toFramebuffer(activity->getSafeAreaInsets()); },
        .orientation = [activity] { return activity->getOrientation(); },
        .lockOrientation = [activity](Orientation value, std::function<void(SystemAnswer answer)> callback) { lockOrientation(*activity, value, callback); },
        .statusBar = [activity](platform::Window::StatusBar value) { activity->setStatusBar(static_cast<int>(value)); },
        .statusBarHeight = [activity] { return activity->getStatusBarHeight() * NativeWindow::getScale(); },
        .navigationBar = [activity](bool visible) { activity->setNavigationBarVisible(visible); },
        .systemGestures = [activity](platform::Window::SystemGestures value) { activity->setSystemGestures(static_cast<int>(value)); },
        .fold = [activity] { return getFold(*activity); },
        .cutouts = [activity](std::vector<math::Rect2D>& cutouts) { getCutouts(*activity, cutouts); },
        .round = [activity] { return activity->isScreenRound(); },
        .ambient = [activity] { return activity->getAmbient(); }};
}
// clang-format on

// The activity takes the orientation that the app asks for, while the screen of a TV stays in landscape. On a large screen Android turns and resizes the window whatever the app asks, and the orientation holds again once the device shows the app on a smaller one, such as a foldable device that closes.
void Services::lockOrientation(Activity& activity, Orientation value, const std::function<void(SystemAnswer answer)>& callback) {
    if (activity.isTelevision()) {
        callback({.state = SystemAnswer::State::Unsupported, .message = "The screen of a TV stays in landscape, so it takes no lock of its orientation."});
        return;
    }

    activity.lockOrientation(static_cast<int>(value));
    if (value != Orientation::Any && activity.isWindowShapeFree()) {
        callback({.state = SystemAnswer::State::Unsupported, .message = "Android turns and resizes the window of an app on a large screen with the device and the person, so it ignores a lock of its orientation."});
        return;
    }

    callback({.state = SystemAnswer::State::Granted});
}

std::optional<Fold> Services::getFold(Activity& activity) {
    std::optional<Fold> fold = activity.getFold();
    if (fold) {
        fold->bounds = Activity::toFramebuffer(fold->bounds);
    }

    return fold;
}

void Services::getCutouts(Activity& activity, std::vector<math::Rect2D>& cutouts) {
    activity.getCutouts(cutouts);

    for (math::Rect2D& cutout : cutouts) {
        cutout = Activity::toFramebuffer(cutout);
    }
}

std::unique_ptr<NativeVideoDecoder> Services::openVideo(std::shared_ptr<io::PackageReader> file, std::string_view path) {
    return std::make_unique<VideoDecoder>(std::move(file), path);
}

// The engine reads the sticks and buttons of controllers on Android from their input events, which carry none of their motion sensors.
void Services::setGamepadMotion(input::GamepadMotion::Sensors) {}

} // namespace haylen::platform::android
