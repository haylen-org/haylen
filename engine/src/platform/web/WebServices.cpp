#include "platform/web/WebServices.hpp"

#include <emscripten/emscripten.h>

#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <filesystem>
#include <optional>
#include <span>
#include <stdexcept>
#include <string>
#include <system_error>
#include <utility>
#include <vector>

#include "haylen/content/Bootstrap.hpp"
#include "haylen/content/BundledPackage.hpp"
#include "haylen/core/Json.hpp"
#include "haylen/core/Log.hpp"
#include "haylen/io/Package.hpp"
#include "platform/AccessibilityService.hpp"
#include "platform/ClipboardService.hpp"
#include "platform/DeviceScreenService.hpp"
#include "platform/GamepadsService.hpp"
#include "platform/NativeCallsService.hpp"
#include "platform/NativeWindow.hpp"
#include "platform/OutputsService.hpp"
#include "platform/ScreensService.hpp"
#include "platform/SystemDisplaysService.hpp"
#include "platform/SystemService.hpp"
#include "platform/TextInputService.hpp"
#include "platform/UserDataService.hpp"
#include "platform/VideoDecodersService.hpp"
#include "platform/sdl/Runtime.hpp"
#include "platform/sdl/WindowService.hpp"
#include "platform/web/BrowserAudioOutput.hpp"
#include "platform/web/BrowserPeerConnections.hpp"
#include "platform/web/BrowserWebSockets.hpp"
#include "platform/web/BrowserWebTransports.hpp"
#include "platform/web/WebAccessibilitySettings.hpp"
#include "platform/web/WebBattery.hpp"
#include "platform/web/WebBridge.hpp"
#include "platform/web/WebContentStore.hpp"
#include "platform/web/WebDisplays.hpp"
#include "platform/web/WebEditor.hpp"
#include "platform/web/WebLanguages.hpp"
#include "platform/web/WebNetwork.hpp"
#include "platform/web/WebOutputs.hpp"
#include "platform/web/WebPage.hpp"
#include "platform/web/WebStoreFiles.hpp"
#include "platform/web/WebStreams.hpp"
#include "platform/web/WebTextInput.hpp"
#include "platform/web/WebTheme.hpp"
#include "platform/web/WebTimeZone.hpp"
#include "platform/web/WebVideoDecoder.hpp"
#include "platform/worker/Runtime.hpp"
#include "platform/worker/WindowService.hpp"

// The engine side of `platform/web/haylen-runtime.js` lives in `Module.haylenRuntime`, whose `page` is the page side of `platform/web/haylen-page.js` on the page or the link that posts to it in the Worker mode.

// clang-format off
EM_JS(void, haylen_js_rumble_gamepad, (int index, float low, float high, float seconds), {
    Module.haylenRuntime.page.rumbleGamepad(index, low, high, seconds);
});

EM_JS(void, haylen_js_log, (int level, const char* message), {
    Module.haylenRuntime.page.reportLog(level, UTF8ToString(message));
});

EM_JS(void, haylen_js_safe_area, (float* insets), {
    const values = Module.haylenRuntime.page.safeAreaInsets();
    for (let index = 0; index < 4; ++index) {
        HEAPF32[(insets >> 2) + index] = values[index];
    }
});

EM_JS(int, haylen_js_fold, (float* values), {
    const fold = Module.haylenRuntime.page.fold();
    if (!fold) {
        return 0;
    }

    for (let index = 0; index < 8; ++index) {
        HEAPF32[(values >> 2) + index] = fold[index];
    }

    return 1;
});

EM_JS(void, haylen_js_persist, (), {
    Module.haylenRuntime.userData.persist();
});

EM_JS(void, haylen_js_shutdown, (), {
    Module.haylenRuntime.editor.reportShutdown();
});

EM_JS(char*, haylen_js_user_data_root, (), {
    return stringToNewUTF8(Module.haylenRuntime.userData.root);
});

EM_JS(char*, haylen_js_user_data_refusal, (), {
    return stringToNewUTF8(Module.haylenRuntime.userData.refusal);
});

EM_JS(int, haylen_js_orientation, (), {
    return Module.haylenRuntime.page.orientation();
});

EM_JS(char*, haylen_js_system_info, (), {
    return stringToNewUTF8(Module.haylenRuntime.page.systemInfo());
});

EM_JS(void, haylen_js_update_accessibility, (const std::byte* records, size_t size), {
    Module.haylenRuntime.page.accessibility.update(HEAPU8.slice(records, records + size));
});

EM_JS(void, haylen_js_announce, (const char* text, int interrupt), {
    Module.haylenRuntime.page.accessibility.announce(UTF8ToString(text), interrupt > 0);
});

EM_JS(char*, haylen_js_release_address, (), {
    return stringToNewUTF8(Module.haylenRuntime.releaseAddress);
});
// clang-format on

namespace haylen::platform {

// The page puts the element that holds the canvas in fullscreen, locks the pointer during an input of the person, keeps the screen on through a wake lock and shows a splash of its own, and its app never ends itself.
void WebServices::provideOnPage(RuntimePlugin& runtime) {
    const auto page = std::make_shared<WebPage>();
    // clang-format off
    sdl::WindowService::Parts parts{
        .isFullscreen = &WebPage::isFullscreen,
        .setFullscreen = [page](bool value, std::string_view display, sdl::WindowService::Answer answer) { page->setFullscreen(value, display, std::move(answer)); },
        .refuseMouseMode = &WebPage::refuseMouseMode,
        .awaitMouseLock = [page](sdl::WindowService::Answer answer) { page->awaitPointerLock(true, std::move(answer)); },
        .endSplashScreen = &WebPage::endSplashScreen,
        .keepScreenOn = [page](bool value, sdl::WindowService::Answer answer) { page->setScreenKeptOn(value, std::move(answer)); },
        .canQuit = false};
    // clang-format on
    const auto window = std::make_shared<sdl::WindowService>(std::move(parts));
    runtime.addCapability(window);
    provide(runtime, page, port::Provision::of(window));
}

void WebServices::provideInWorker(RuntimePlugin& runtime) {
    const auto page = std::make_shared<WebPage>();
    provide(runtime, page, port::Provision::of(std::make_shared<worker::WindowService>(page)));
}

// The page, the editor, the streams and the outputs keep what the calls of the page answer later, so the process holds each one, and the exports of the module reach them through it.
void WebServices::provide(RuntimePlugin& runtime, const std::shared_ptr<WebPage>& page, port::Provision window) {
    // clang-format off
    const auto system = std::make_shared<SystemService>("web", &WebServices::getSystemInfo, [] { return true; }, [] { return true; });
    // clang-format on
    const auto userData = std::make_shared<UserDataService>(&WebServices::getUserDataDirectory, &WebServices::persistUserData, &WebServices::getUserDataRefusal);
    const auto nativeCalls = std::make_shared<NativeCallsService>(&WebBridge::getNativePlugins, &WebBridge::dispatch, &WebBridge::cancel, &WebBridge::reportError);
    const auto screens = std::make_shared<ScreensService>(&WebBridge::openScreen, &WebBridge::cancelScreen);
    // clang-format off
    const auto displays = std::make_shared<SystemDisplaysService>(&WebDisplays::getDisplays, &WebDisplays::getWindowDisplayId, &WebDisplays::hasUnlistedDisplays, [page](std::function<void(SystemAnswer answer)> callback) { page->requestEveryScreen(std::move(callback)); }, &WebServices::getWindowFrame);
    const auto deviceScreen = std::make_shared<DeviceScreenService>(DeviceScreenService::Functions{
        .safeArea = &WebServices::getSafeAreaInsets,
        .orientation = &WebServices::getOrientation,
        .lockOrientation = [page](Orientation value, std::function<void(SystemAnswer answer)> callback) { page->lockOrientation(value, std::move(callback)); },
        .statusBar = &WebServices::setStatusBar,
        .statusBarHeight = &WebServices::getStatusBarHeight,
        .systemGestures = &WebServices::setSystemGestures,
        .fold = &WebServices::getFold,
        .cutouts = &WebServices::getCutouts});
    const auto clipboard = std::make_shared<ClipboardService>(ClipboardService::Functions{
        .write = [page](std::string_view text, std::function<void(SystemAnswer answer)> callback) { page->setClipboard(text, std::move(callback)); },
        .text = &WebPage::getClipboard,
        .read = [page](std::function<void(SystemAnswer answer, std::string text)> callback) { page->readClipboard(std::move(callback)); }});
    // clang-format on
    const auto gamepads = std::make_shared<GamepadsService>(GamepadsService::Functions{.poll = &WebServices::pollGamepads, .motion = &WebServices::setGamepadMotion, .rumble = &WebServices::rumbleGamepad});
    const auto webTextInput = std::make_shared<WebTextInput>();
    const auto textInput = std::make_shared<TextInputService>([webTextInput]() -> TextInput& { return *webTextInput; });
    const auto webOutputs = std::make_shared<WebOutputs>();
    // clang-format off
    const auto outputs = std::make_shared<OutputsService>(OutputsService::Functions{
        .open = [webOutputs](std::uint32_t number, std::string_view display, const Output::Options& options) { return openOutput(*webOutputs, number, display, options); },
        .close = [webOutputs](std::uint32_t number) { webOutputs->close(number); },
        .report = [webOutputs](std::uint32_t number) { return webOutputs->getReport(number); }});
    // clang-format on
    runtime.provide(std::move(window));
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
    runtime.provide(port::Provision::of(std::make_shared<audio::BrowserAudioOutput>()));
    runtime.addCapability(page);
    runtime.addCapability(std::make_shared<WebEditor>());
    runtime.addCapability(std::make_shared<WebStreams>());
    runtime.addCapability(webOutputs);
    runtime.addCapability(std::make_shared<WebContentStore>());
    const auto webSockets = std::make_shared<net::BrowserWebSockets>();
    runtime.addCapability(webSockets);
    runtime.provide(port::Provision::of(webSockets));
    const auto peerConnections = std::make_shared<BrowserPeerConnections>();
    runtime.addCapability(peerConnections);
    runtime.provide(port::Provision::of(peerConnections));
    if (BrowserWebTransports::isAvailable()) {
        const auto webTransports = std::make_shared<BrowserWebTransports>();
        runtime.addCapability(webTransports);
        runtime.provide(port::Provision::of(webTransports));
    }

    runtime.provide(port::Provision::of(std::make_shared<VideoDecodersService>(&WebServices::openVideo)));
    runtime.provide(port::Provision::of(std::make_shared<AccessibilityService>(&WebServices::isTreeWanted, &WebServices::showTree, &WebServices::announce, AccessibilityService::LiveRegions::Platform)));
    runtime.addObserver(std::make_unique<WebLanguages>());
    runtime.addObserver(std::make_unique<WebTimeZone>());
    runtime.addObserver(std::make_unique<WebBattery>());
    runtime.addObserver(std::make_unique<WebTheme>());
    runtime.addObserver(std::make_unique<WebAccessibilitySettings>());
    runtime.addObserver(std::make_unique<WebNetwork>());
    runtime.setPhases({.launch = {}, .end = &WebServices::endProcess});
}

// The page hears every line of the log from the start of the process, the lines of the player that starts before the window included.
void WebServices::forwardLog() {
    // clang-format off
    core::Log::addListener([](core::Log::Level level, std::string_view message) {
        haylen_js_log(static_cast<int>(level), std::string(message).c_str());
    });
    // clang-format on
}

// The page that disposes of the runtime learns that the process ended, so it closes what the browser keeps for it.
void WebServices::endProcess() {
    haylen_js_shutdown();
}

// A page holds the manifests and the app domain of its release, and the shards of its content stay next to the page, where downloads read them, while the web app of a CMake project preloads its package there. A page with neither, such as a page of the web editor before its first project, plays the empty package of the editor, which shows no app until the editor runs one.
std::shared_ptr<io::Package> WebServices::openBundledPackage() {
    char* address = haylen_js_release_address();
    std::string remote(address);
    std::free(address);
    std::error_code error;
    if (remote.empty() && !std::filesystem::exists(std::filesystem::path(kBundleFolder), error)) {
        return WebEditor::createEditorPackage();
    }

    // clang-format off
    return content::BundledPackage::open(io::Package::openDirectory(std::filesystem::path(kBundleFolder)), content::Bootstrap::find(), [](std::string_view) { return std::make_unique<WebStoreFiles>(); }, std::move(remote));
    // clang-format on
}

// The page mounts IndexedDB at the root of the user data, `/persistent` or the folder of its storage namespace, and loads it before the runtime starts.
std::filesystem::path WebServices::getUserDataDirectory(std::string_view identifier) {
    char* root = haylen_js_user_data_root();
    std::filesystem::path folder(root);
    std::free(root);
    return folder / std::string(identifier);
}

void WebServices::persistUserData() {
    haylen_js_persist();
}

// The user data of a page belongs to the one tab of the site that holds its lock, which the page takes before the runtime starts.
std::string WebServices::getUserDataRefusal() {
    char* refusal = haylen_js_user_data_refusal();
    std::string sentence(refusal);
    std::free(refusal);
    return sentence;
}

// The canvas is the window, and the page gives it no desktop.
math::Rect2D WebServices::getWindowFrame() {
    return {0.0F, 0.0F, NativeWindow::getFramebufferSize().x / NativeWindow::getScale(), NativeWindow::getFramebufferSize().y / NativeWindow::getScale()};
}

math::Insets WebServices::getSafeAreaInsets() {
    std::array<float, 4> insets{};
    haylen_js_safe_area(insets.data());
    return {.left = insets[0], .top = insets[1], .right = insets[2], .bottom = insets[3]};
}

Orientation WebServices::getOrientation() {
    return static_cast<Orientation>(haylen_js_orientation());
}

// The status bar of a phone belongs to the browser, which shows it above the page.
void WebServices::setStatusBar(Window::StatusBar) {}

// A page has no say over the swipes that the system and the browser take at the edges of the screen.
void WebServices::setSystemGestures(Window::SystemGestures) {}

float WebServices::getStatusBarHeight() {
    return 0.0F;
}

// The page reads the segments of the viewport, which a browser splits at the fold of the device, and the posture of the device.
std::optional<Fold> WebServices::getFold() {
    std::array<float, 8> values{};
    if (haylen_js_fold(values.data()) == 0) {
        return std::nullopt;
    }

    return Fold{.bounds = math::Rect2D::fromMinMax({values[0], values[1]}, {values[2], values[3]}), .axis = values[4] != 0.0F ? Fold::Axis::Vertical : Fold::Axis::Horizontal, .state = values[5] != 0.0F ? Fold::State::HalfOpened : Fold::State::Flat, .separating = values[6] != 0.0F, .occluding = values[7] != 0.0F};
}

// Browsers tell the insets that cutouts take through `env(safe-area-inset-*)`, never the shapes of the cutouts.
void WebServices::getCutouts(std::vector<math::Rect2D>& cutouts) {
    cutouts.clear();
}

// Browsers limit what pages learn about the device on purpose, so most values stay empty, and the page reads the rest before the runtime starts.
SystemInfo WebServices::getSystemInfo() {
    char* text = haylen_js_system_info();
    const core::Json details = core::Json::parse(text);
    std::free(text);
    return {
        .os = SystemInfo::Os::Web,
        .osVersion = details.value("osVersion", std::string()),
        .deviceModel = details.value("deviceModel", std::string()),
        .deviceKind = SystemInfo::DeviceKind::Browser,
        .cpuCores = details.value("cpuCores", 0),
        .memoryBytes = details.value("memoryBytes", std::uint64_t{0}),
    };
}

// Browsers never tell whether a screen reader runs, so the page keeps its mirror of the UI current all the time.
bool WebServices::isTreeWanted() noexcept {
    return true;
}

void WebServices::showTree(const std::shared_ptr<const AccessibilityElements>& elements, const AccessibilityElements::Changes& changes) {
    const std::vector<std::byte> records = elements->write(changes);
    haylen_js_update_accessibility(records.data(), records.size());
}

void WebServices::announce(std::string_view text, bool interrupt) {
    haylen_js_announce(std::string(text).c_str(), interrupt ? 1 : 0);
}

// The page reads the controllers itself in the Worker mode and posts them to the worker, and SDL reads them through the Gamepad API on the page.
void WebServices::pollGamepads(std::span<input::GamepadState> states) {
    if (worker::Runtime* runtime = worker::Runtime::find()) {
        runtime->getGamepads().poll(states);
        return;
    }

    sdl::Runtime::pollGamepads(states);
}

void WebServices::rumbleGamepad(std::size_t slot, float low, float high, float seconds) {
    if (worker::Runtime* runtime = worker::Runtime::find()) {
        if (const std::optional<std::size_t> browserIndex = runtime->getGamepads().getIndex(slot)) {
            haylen_js_rumble_gamepad(static_cast<int>(*browserIndex), low, high, seconds);
        }

        return;
    }

    sdl::Runtime::rumbleGamepad(slot, low, high, seconds);
}

// The Gamepad API tells pages nothing of the motion sensors of controllers in the Worker mode.
void WebServices::setGamepadMotion(input::GamepadMotion::Sensors sensors) {
    if (worker::Runtime::find() != nullptr) {
        return;
    }

    sdl::Runtime::setGamepadMotion(sensors);
}

// The page opens a window of the browser on the screen of the output and hands its canvas to the WebGPU device, on the page or in the worker of the Worker mode.
std::string WebServices::openOutput(WebOutputs& webOutputs, std::uint32_t number, std::string_view display, const Output::Options& options) {
    worker::Runtime* runtime = worker::Runtime::find();
    const gpu::Device::Api api = runtime != nullptr ? runtime->getWindow().getApi() : sdl::Runtime::find()->getWindow().getApi();
    const int sampleCount = runtime != nullptr ? runtime->getWindow().getSampleCount() : sdl::Runtime::find()->getWindow().getSampleCount();
    if (api != gpu::Device::Api::WebGpu) {
        return "A WebGL2 context draws only into its own canvas, so the page shows outputs on other screens only through WebGPU.";
    }

    webOutputs.open(number, display, options, sampleCount);
    return {};
}

std::unique_ptr<NativeVideoDecoder> WebServices::openVideo(std::shared_ptr<io::PackageReader> file, std::string_view path) {
    return std::make_unique<WebVideoDecoder>(*file, path);
}

} // namespace haylen::platform
