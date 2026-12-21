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
#include "platform/web/BrowserWebSockets.hpp"
#include "platform/web/WebContentStore.hpp"
#include "platform/web/WebDisplays.hpp"
#include "platform/web/WebOutputs.hpp"
#include "platform/web/WebPage.hpp"
#include "platform/web/WebStoreFiles.hpp"
#include "platform/web/WebTextInput.hpp"
#include "platform/web/WebVideoDecoder.hpp"
#include "platform/worker/Runtime.hpp"
#include "platform/worker/WindowService.hpp"

// The engine side of `platform/web/haylen-runtime.js` lives in `Module.haylenRuntime`, whose `page` is the page side of `platform/web/haylen-page.js` on the page or the link that posts to it in the Worker mode.

// clang-format off
EM_JS(void, haylen_js_dispatch, (double call, const char* method, const char* params, const uint32_t* buffers, int count), {
    Module.haylenRuntime.page.dispatch(call, UTF8ToString(method), UTF8ToString(params), HaylenEngineCalls.readBuffers(buffers, count));
});

EM_JS(void, haylen_js_rumble_gamepad, (int index, float low, float high, float seconds), {
    Module.haylenRuntime.page.rumbleGamepad(index, low, high, seconds);
});

EM_JS(void, haylen_js_cancel, (double call), {
    Module.haylenRuntime.page.cancel(call);
});

EM_JS(void, haylen_js_open_screen, (double id, const char* plugin, const char* screen, const char* params, const uint32_t* buffers, int count, const char* state), {
    Module.haylenRuntime.page.openScreen(id, UTF8ToString(plugin), UTF8ToString(screen), UTF8ToString(params), HaylenEngineCalls.readBuffers(buffers, count), UTF8ToString(state));
});

EM_JS(void, haylen_js_cancel_screen, (double id), {
    Module.haylenRuntime.page.cancelScreen(id);
});

EM_JS(void, haylen_js_error, (const char* json), {
    Module.haylenRuntime.page.reportError(JSON.parse(UTF8ToString(json)));
});

EM_JS(char*, haylen_js_native_plugins, (), {
    return stringToNewUTF8(JSON.stringify(Module.haylenRuntime.page.nativePlugins()));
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

EM_JS(char*, haylen_js_languages, (), {
    return stringToNewUTF8(Module.haylenRuntime.page.languages());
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
    sdl::WindowService::Parts parts{.isFullscreen = &WebPage::isFullscreen, .setFullscreen = &WebPage::setFullscreen, .refuseMouseMode = &WebPage::refuseMouseMode, .awaitMouseLock = &WebServices::awaitPointerLock, .endSplashScreen = &WebPage::endSplashScreen, .keepScreenOn = &WebPage::setScreenKeptOn, .canQuit = false};
    const auto window = std::make_shared<sdl::WindowService>(std::move(parts));
    runtime.addCapability(window);
    provide(runtime, port::Provision::of(window));
}

void WebServices::awaitPointerLock(std::function<void(SystemAnswer answer)> answer) {
    WebPage::awaitPointerLock(true, std::move(answer));
}

void WebServices::provideInWorker(RuntimePlugin& runtime) {
    provide(runtime, port::Provision::of(std::make_shared<worker::WindowService>()));
}

void WebServices::provide(RuntimePlugin& runtime, port::Provision window) {
    // clang-format off
    const auto system = std::make_shared<SystemService>("web", &WebServices::getSystemInfo, [] { return true; }, [] { return true; });
    // clang-format on
    const auto userData = std::make_shared<UserDataService>(&WebServices::getUserDataDirectory, &WebServices::persistUserData, &WebServices::getUserDataRefusal);
    const auto nativeCalls = std::make_shared<NativeCallsService>(&WebServices::getNativePlugins, &WebServices::dispatch, &WebServices::cancel, &WebServices::reportError);
    const auto screens = std::make_shared<ScreensService>(&WebServices::openScreen, &WebServices::cancelScreen);
    const auto displays = std::make_shared<SystemDisplaysService>(&WebDisplays::getDisplays, &WebDisplays::getWindowDisplayId, &WebDisplays::hasUnlistedDisplays, &WebPage::requestEveryScreen, &WebServices::getWindowFrame);
    const auto deviceScreen = std::make_shared<DeviceScreenService>(DeviceScreenService::Functions{.safeArea = &WebServices::getSafeAreaInsets, .orientation = &WebServices::getOrientation, .lockOrientation = &WebServices::lockOrientation, .statusBar = &WebServices::setStatusBar, .statusBarHeight = &WebServices::getStatusBarHeight, .systemGestures = &WebServices::setSystemGestures, .fold = &WebServices::getFold, .cutouts = &WebServices::getCutouts});
    const auto clipboard = std::make_shared<ClipboardService>(ClipboardService::Functions{.write = &WebPage::setClipboard, .text = &WebPage::getClipboard, .read = &WebPage::readClipboard});
    const auto gamepads = std::make_shared<GamepadsService>(GamepadsService::Functions{.poll = &WebServices::pollGamepads, .motion = &WebServices::setGamepadMotion, .rumble = &WebServices::rumbleGamepad});
    const auto webTextInput = std::make_shared<WebTextInput>();
    const auto textInput = std::make_shared<TextInputService>([webTextInput]() -> TextInput& { return *webTextInput; });
    const auto outputs = std::make_shared<OutputsService>(OutputsService::Functions{.open = &WebServices::openOutput, .close = &WebOutputs::close, .report = &WebOutputs::getReport});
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
    runtime.addCapability(std::make_shared<WebContentStore>());
    const auto webSockets = std::make_shared<net::BrowserWebSockets>();
    runtime.addCapability(webSockets);
    runtime.provide(port::Provision::of(webSockets));
    runtime.provide(port::Provision::of(std::make_shared<VideoDecodersService>(&WebServices::openVideo)));
    runtime.provide(port::Provision::of(std::make_shared<AccessibilityService>(&WebServices::isTreeWanted, &WebServices::showTree, &WebServices::announce, AccessibilityService::LiveRegions::Platform)));
    runtime.setPhases({.launch = &WebServices::launchPlatform, .end = &WebServices::endProcess});
}

// The page hears every line of the log from the start of the process, the lines of the player that starts before the window included.
void WebServices::forwardLog() {
    // clang-format off
    core::Log::addListener([](core::Log::Level level, std::string_view message) {
        haylen_js_log(static_cast<int>(level), std::string(message).c_str());
    });
    // clang-format on
}

// The languages are known before the first app starts, so it never starts in a language that the page then changes.
void WebServices::launchPlatform() {
    char* languages = haylen_js_languages();
    WebPage::setLanguages(languages);
    std::free(languages);
}

// The page that disposes of the runtime learns that the process ended, so it closes what the browser keeps for it.
void WebServices::endProcess() {
    haylen_js_shutdown();
}

void WebServices::reportError(std::string_view report) {
    haylen_js_error(std::string(report).c_str());
}

// The plugins with a web part are the ones whose context the page created.
std::vector<std::string> WebServices::getNativePlugins() {
    char* json = haylen_js_native_plugins();
    const core::Json ids = core::Json::parse(json);
    std::free(json);
    return ids.get<std::vector<std::string>>();
}

// A page holds the manifests and the app domain of its release, and the shards of its content stay next to the page, where downloads read them, while the web app of a CMake project preloads its package there. A page with neither, such as a page of the web editor before its first project, plays the empty package of the editor, which shows no app until the editor runs one.
std::shared_ptr<io::Package> WebServices::openBundledPackage() {
    char* address = haylen_js_release_address();
    std::string remote(address);
    std::free(address);
    std::error_code error;
    if (remote.empty() && !std::filesystem::exists(std::filesystem::path(kBundleFolder), error)) {
        return WebPage::createEditorPackage();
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

// Browsers lock the screen orientation only where the Screen Orientation API allows it, which usually means a fullscreen page on a phone, and the page answers once the browser settled the lock.
void WebServices::lockOrientation(Orientation value, std::function<void(SystemAnswer answer)> callback) {
    WebPage::lockOrientation(value, std::move(callback));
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

// The page acquires its own reference to every view while the dispatch runs, since the bridge holds the views until it returns.
void WebServices::dispatch(std::uint64_t id, std::string_view method, std::string_view paramsJson, std::span<const std::vector<std::byte>> buffers, std::span<const varn::dataview::DataView>) {
    const std::vector<std::uint32_t> table = WebPage::describeBuffers(buffers);
    haylen_js_dispatch(static_cast<double>(id), std::string(method).c_str(), std::string(paramsJson).c_str(), table.data(), static_cast<int>(buffers.size()));
}

void WebServices::cancel(std::uint64_t id) {
    haylen_js_cancel(static_cast<double>(id));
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
std::string WebServices::openOutput(std::uint32_t number, std::string_view display, const Output::Options& options) {
    worker::Runtime* runtime = worker::Runtime::find();
    const gpu::Device::Api api = runtime != nullptr ? runtime->getWindow().getApi() : sdl::Runtime::find()->getWindow().getApi();
    const int sampleCount = runtime != nullptr ? runtime->getWindow().getSampleCount() : sdl::Runtime::find()->getWindow().getSampleCount();
    if (api != gpu::Device::Api::WebGpu) {
        return "A WebGL2 context draws only into its own canvas, so the page shows outputs on other screens only through WebGPU.";
    }

    WebOutputs::open(number, display, options, sampleCount);
    return {};
}

std::unique_ptr<NativeVideoDecoder> WebServices::openVideo(std::shared_ptr<io::PackageReader> file, std::string_view path) {
    return std::make_unique<WebVideoDecoder>(*file, path);
}

// The page opens the screen before the call returns, one frame after the request, so a popup opens while the tap that asked for it still counts as an activation of the user.
void WebServices::openScreen(const ScreenRequest& request) {
    const std::vector<std::uint32_t> table = WebPage::describeBuffers(request.params.buffers);
    haylen_js_open_screen(static_cast<double>(request.id), request.plugin.c_str(), request.screen.c_str(), request.params.json.dump().c_str(), table.data(), static_cast<int>(request.params.buffers.size()), request.state.dump().c_str());
}

void WebServices::cancelScreen(std::uint64_t id) {
    haylen_js_cancel_screen(static_cast<double>(id));
}

} // namespace haylen::platform
