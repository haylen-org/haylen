#include "runtime/web/Services.hpp"

#include <emscripten/emscripten.h>

#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <filesystem>
#include <format>
#include <optional>
#include <span>
#include <stdexcept>
#include <string>
#include <system_error>
#include <utility>
#include <vector>

#include "core/kernel/LifetimesService.hpp"
#include "haylen/content/Bootstrap.hpp"
#include "haylen/content/BundledPackage.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/Json.hpp"
#include "haylen/core/Log.hpp"
#include "haylen/io/Package.hpp"
#include "io/Address.hpp"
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
#include "runtime/NativeWindow.hpp"
#include "runtime/Process.hpp"
#include "runtime/SharedContainerService.hpp"
#include "runtime/UserDataService.hpp"
#include "runtime/sdl/Runtime.hpp"
#include "runtime/sdl/WindowService.hpp"
#include "runtime/web/AccessibilitySettings.hpp"
#include "runtime/web/AudioOutput.hpp"
#include "runtime/web/AudioSession.hpp"
#include "runtime/web/Battery.hpp"
#include "runtime/web/Bridge.hpp"
#include "runtime/web/ContentStore.hpp"
#include "runtime/web/Displays.hpp"
#include "runtime/web/Editor.hpp"
#include "runtime/web/Formatter.hpp"
#include "runtime/web/Languages.hpp"
#include "runtime/web/NativeListeners.hpp"
#include "runtime/web/NativeViews.hpp"
#include "runtime/web/Network.hpp"
#include "runtime/web/Notices.hpp"
#include "runtime/web/Outputs.hpp"
#include "runtime/web/Page.hpp"
#include "runtime/web/PeerConnections.hpp"
#include "runtime/web/StartScreen.hpp"
#include "runtime/web/StoreFiles.hpp"
#include "runtime/web/Streams.hpp"
#include "runtime/web/TextInput.hpp"
#include "runtime/web/Theme.hpp"
#include "runtime/web/TimeZone.hpp"
#include "runtime/web/TurnScreen.hpp"
#include "runtime/web/VideoDecoder.hpp"
#include "runtime/web/WebSockets.hpp"
#include "runtime/web/WebTransports.hpp"
#include "runtime/web/xr/Runtime.hpp"
#include "runtime/worker/Runtime.hpp"
#include "runtime/worker/WindowService.hpp"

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

EM_JS(char*, haylen_js_app_refusal, (), {
    return stringToNewUTF8(JSON.stringify(Module.haylenRuntime.appRefusal));
});

EM_JS(char*, haylen_js_package_address, (), {
    return stringToNewUTF8(Module.haylenRuntime.packageAddress());
});

EM_JS(char*, haylen_js_user_data_refusal, (), {
    return stringToNewUTF8(Module.haylenRuntime.userData.refusal);
});

EM_JS(char*, haylen_js_app_group_refusal, (const char* group), {
    return stringToNewUTF8(Module.haylenRuntime.userData.groupRefusal(UTF8ToString(group)));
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

EM_JS(void, haylen_js_update_output_accessibility, (int output, const std::byte* records, size_t size), {
    Module.haylenRuntime.page.updateOutputAccessibility(output, HEAPU8.slice(records, records + size));
});

EM_JS(void, haylen_js_announce, (const char* text, int interrupt), {
    Module.haylenRuntime.page.accessibility.announce(UTF8ToString(text), interrupt > 0);
});

EM_JS(char*, haylen_js_release_address, (), {
    return stringToNewUTF8(Module.haylenRuntime.releaseAddress);
});
// clang-format on

namespace haylen::platform::web {

// The page puts the element that holds the canvas in fullscreen, locks the pointer during an input of the person, keeps the screen on through a wake lock and shows a splash of its own, and its app never ends itself.
void Services::provideOnPage(RuntimePlugin& runtime) {
    const auto page = std::make_shared<Page>(&Services::followRawMouseOnPage);
    // clang-format off
    sdl::WindowService::Parts parts{
        .isFullscreen = &Page::isFullscreen,
        .setFullscreen = [page](bool value, std::string_view display, sdl::WindowService::Answer answer) { page->setFullscreen(value, display, std::move(answer)); },
        .refuseMouseMode = &Page::refuseMouseMode,
        .lockPointer = [page](bool value, bool raw, sdl::WindowService::Answer answer) { page->lockPointer(value, raw, std::move(answer)); },
        .endSplashScreen = &Page::endSplashScreen,
        .keepScreenOn = [page](bool value, sdl::WindowService::Answer answer) { page->setScreenKeptOn(value, std::move(answer)); },
        .canQuit = false};
    // clang-format on
    const auto window = std::make_shared<sdl::WindowService>(std::move(parts));
    runtime.addCapability(window);
    provide(runtime, page, port::Provision::of(window));
    provideXr(runtime, std::make_shared<xr::Runtime>(true));
    // The page runs the frames, so its main thread is the frame thread, and the works of plugins run in the next iteration of SDL.
    // clang-format off
    runtime.provide(port::Provision::of(std::make_shared<NativeHandlesService>([selector = Page::getCanvasSelector()] {
        NativeHandlesClient::Handles handles = sdl::Runtime::getNativeHandles();
        handles.canvas = selector;
        return handles;
    })));
    runtime.provide(port::Provision::of(std::make_shared<MainThreadService>(MainThreadService::Functions{
        .lifetimes = []() -> core::LifetimesService& { return Process::getCurrent().getKernel().getLifetimes(); },
        .dispatch = &sdl::Runtime::postToMain,
        .post = &sdl::Runtime::postToMain,
        .frameOnMain = true})));
    // clang-format on
}

void Services::provideInWorker(RuntimePlugin& runtime) {
    const auto page = std::make_shared<Page>(&Services::followRawMouseInWorker);
    provide(runtime, page, port::Provision::of(std::make_shared<worker::WindowService>(page)));
    provideXr(runtime, std::make_shared<xr::Runtime>(false));
    // The worker draws into the canvas that the page hands it, and the page runs on another thread, which native code does not reach.
    // clang-format off
    runtime.provide(port::Provision::of(std::make_shared<NativeHandlesService>([selector = Page::getCanvasSelector()] {
        return NativeHandlesClient::Handles{.system = NativeHandlesClient::System::Web, .canvas = selector, .frameOnMain = false};
    })));
    // clang-format on
}

// The runtime of XR answers the page and plays its frames, so the process keeps it, and the engine finds it as the runtime of XR of the platform.
void Services::provideXr(RuntimePlugin& runtime, const std::shared_ptr<xr::Runtime>& xr) {
    runtime.addCapability(xr);
    runtime.provide(port::Provision::of(std::make_shared<xr::Runtime::System>(xr)));
}

// The moves of SDL on the page and the moves that the page posts to the worker report the raw movement of the mouse while the page tells that its lock gives it, and the runtime that plays hears it.
void Services::followRawMouseOnPage(bool raw) {
    if (sdl::Runtime* running = sdl::Runtime::find()) {
        running->setRawMotion(raw);
    }
}

void Services::followRawMouseInWorker(bool raw) {
    if (worker::Runtime* running = worker::Runtime::find()) {
        running->setRawMotion(raw);
    }
}

// The page, the editor, the streams and the outputs keep what the calls of the page answer later, so the process holds each one, and the exports of the module reach them through it.
void Services::provide(RuntimePlugin& runtime, const std::shared_ptr<Page>& page, port::Provision window) {
    // clang-format off
    const auto system = std::make_shared<SystemService>("web", &Services::getSystemInfo, [] { return true; }, [] { return true; }, [] { return false; });
    // clang-format on
    const auto userData = std::make_shared<UserDataService>(UserDataService::Functions{.directory = &Services::getUserDataDirectory, .persist = &Services::persistUserData, .refusal = &Services::getUserDataRefusal});
    const auto nativeCalls = std::make_shared<NativeCallsService>(&Bridge::getNativeParts, &Bridge::dispatch, &Bridge::cancel, &Bridge::deliver, &Editor::hearError);
    const auto screens = std::make_shared<ScreensService>(&Bridge::openScreen, &Bridge::cancelScreen);
    // clang-format off
    const auto displays = std::make_shared<SystemDisplaysService>(&Displays::getDisplays, &Displays::getWindowDisplayId, &Displays::hasUnlistedDisplays, [page](std::function<void(SystemAnswer answer)> callback) { page->requestEveryScreen(std::move(callback)); }, &Services::getWindowFrame);
    const auto deviceScreen = std::make_shared<DeviceScreenService>(DeviceScreenService::Functions{
        .safeArea = &Services::getSafeAreaInsets,
        .orientation = &Services::getOrientation,
        .lockOrientation = [page](Orientation value, std::function<void(SystemAnswer answer)> callback) { page->lockOrientation(value, std::move(callback)); },
        .statusBar = &Services::setStatusBar,
        .statusBarHeight = &Services::getStatusBarHeight,
        .navigationBar = &Services::setNavigationBarVisible,
        .systemGestures = &Services::setSystemGestures,
        .fold = &Services::getFold,
        .cutouts = &Services::getCutouts,
        .round = [] { return false; },
        .ambient = [] { return Ambient{}; }});
    const auto clipboard = std::make_shared<ClipboardService>(ClipboardService::Functions{
        .write = [page](std::string_view text, std::function<void(SystemAnswer answer)> callback) { page->writeClipboard(text, std::move(callback)); },
        .text = &Page::getClipboard,
        .read = [page](std::function<void(SystemAnswer answer, std::string text)> callback) { page->readClipboard(std::move(callback)); }});
    // clang-format on
    const auto gamepads = std::make_shared<GamepadsService>(GamepadsService::Functions{.poll = &Services::pollGamepads, .motion = &Services::setGamepadMotion, .rumble = &Services::rumbleGamepad});
    const auto webTextInput = std::make_shared<TextInput>();
    const auto textInput = std::make_shared<TextInputService>([webTextInput]() -> platform::TextInput& { return *webTextInput; });
    const auto webOutputs = std::make_shared<Outputs>();
    // clang-format off
    const auto outputs = std::make_shared<OutputsService>(OutputsService::Functions{
        .open = [webOutputs](std::uint32_t number, std::string_view display, const Output::Options& options) { return openOutput(*webOutputs, number, display, options); },
        .close = [webOutputs](std::uint32_t number) { webOutputs->close(number); },
        .report = [webOutputs](std::uint32_t number) { return webOutputs->getReport(number); }});
    // clang-format on
    runtime.provide(std::move(window));
    runtime.provide(port::Provision::of(deviceScreen));
    runtime.provide(port::Provision::of(std::make_shared<StartScreen>()));
    runtime.provide(port::Provision::of(std::make_shared<TurnScreen>()));
    runtime.provide(port::Provision::of(clipboard));
    runtime.provide(port::Provision::of(std::make_shared<Notices>(page)));
    runtime.provide(port::Provision::of(gamepads));
    runtime.provide(port::Provision::of(textInput));
    runtime.provide(port::Provision::of(outputs));
    runtime.provide(port::Provision::of(system));
    runtime.provide(port::Provision::of(userData));
    runtime.provide(port::Provision::of(std::make_shared<SharedContainerService>(&Services::getAppGroupFolder)));
    runtime.provide(port::Provision::of(displays));
    runtime.provide(port::Provision::of(nativeCalls));
    runtime.provide(port::Provision::of(screens));
    runtime.provide(port::Provision::of(std::make_shared<AudioOutput>()));
    if (AudioSession::isAvailable()) {
        runtime.provide(port::Provision::of(std::make_shared<AudioSession>(page)));
    }

    runtime.provide(port::Provision::of(std::make_shared<Formatter>()));
    runtime.addCapability(page);
    runtime.addCapability(std::make_shared<Editor>());
    runtime.addCapability(std::make_shared<Streams>());
    runtime.addCapability(std::make_shared<NativeListeners>());
    runtime.addCapability(webOutputs);
    runtime.addCapability(std::make_shared<ContentStore>());
    const auto webSockets = std::make_shared<WebSockets>();
    runtime.addCapability(webSockets);
    runtime.provide(port::Provision::of(webSockets));
    const auto nativeViews = std::make_shared<NativeViews>();
    runtime.addCapability(nativeViews);
    runtime.provide(port::Provision::of(nativeViews));
    const auto peerConnections = std::make_shared<PeerConnections>();
    runtime.addCapability(peerConnections);
    runtime.provide(port::Provision::of(peerConnections));
    if (WebTransports::isAvailable()) {
        const auto webTransports = std::make_shared<WebTransports>();
        runtime.addCapability(webTransports);
        runtime.provide(port::Provision::of(webTransports));
    }

    runtime.provide(port::Provision::of(std::make_shared<SystemVideoDecodersService>(&Services::openVideo)));
    runtime.provide(port::Provision::of(std::make_shared<AccessibilityService>(&Services::isTreeWanted, &Services::showTree, &Services::announce, AccessibilityService::LiveRegions::Platform, AccessibilityService::OutputTrees{.wanted = &Services::isOutputTreeWanted, .show = &Services::showOutputTree})));
    runtime.addObserver(std::make_unique<Languages>());
    runtime.addObserver(std::make_unique<TimeZone>());
    runtime.addObserver(std::make_unique<Battery>());
    runtime.addObserver(std::make_unique<Theme>());
    runtime.addObserver(std::make_unique<AccessibilitySettings>());
    runtime.addObserver(std::make_unique<Network>());
    runtime.setPhases({.launch = {}, .end = &Services::endProcess});
}

// The page hears every line of the log from the start of the process, the lines of the player that starts before the window included.
void Services::forwardLog() {
    // clang-format off
    core::Log::addListener([](core::Log::Level level, std::string_view message) {
        haylen_js_log(static_cast<int>(level), std::string(message).c_str());
    });
    // clang-format on
}

// The page that disposes of the runtime learns that the process ended, so it closes what the browser keeps for it.
void Services::endProcess() {
    haylen_js_shutdown();
}

std::string Services::describeRefusal(const core::Json& refusal) {
    if (refusal.contains("message")) {
        return refusal.at("message").get<std::string>();
    }

    const std::string address = io::Address::describe(refusal.at("address").get<std::string>());
    const std::string what = refusal.contains("plugin") ? std::format("The file \"{}\" of the plugin \"{}\"", address, refusal.at("plugin").get<std::string>()) : std::format("The package at \"{}\"", address);
    return std::format("{} did not download: {}.", what, refusal.at("reason").get<std::string>());
}

// A page that hands over a zipped package plays it instead of the one that ships with the runtime, and one whose package or engine parts of plugins did not download shows the reason. A page holds the manifests and the app domain of its release, and the shards of its content stay next to the page, where downloads read them, while the web app of a CMake project preloads its package there. A page with none of them, such as a page of the web editor before its first project, plays the empty package of the editor, which shows no app until the editor runs one.
std::shared_ptr<io::Package> Services::openBundledPackage() {
    char* text = haylen_js_app_refusal();
    const core::Json refusal = core::Json::parse(text);
    std::free(text);
    if (!refusal.is_null()) {
        throw std::runtime_error(describeRefusal(refusal));
    }

    std::error_code error;
    if (std::filesystem::exists(std::filesystem::path(kPagePackage), error)) {
        if (content::Bootstrap::find() == nullptr) {
            char* location = haylen_js_package_address();
            std::string address(location);
            std::free(location);
            return io::Package::open(kPagePackage, address.empty() ? Editor::editorLocation() : std::move(address));
        }

        core::Log::warning("The release build of the app ignores the package that the page hands over, since it plays only its own release.");
    }

    char* address = haylen_js_release_address();
    std::string remote(address);
    std::free(address);
    if (remote.empty() && !std::filesystem::exists(std::filesystem::path(kBundleFolder), error)) {
        return Editor::createEditorPackage();
    }

    // clang-format off
    return content::BundledPackage::open(io::Package::openFolder(std::filesystem::path(kBundleFolder)), content::Bootstrap::find(), [](std::string_view) { return std::make_unique<StoreFiles>(); }, std::move(remote));
    // clang-format on
}

// The page mounts IndexedDB at the root of the user data, `/persistent` or the folder of its storage namespace, and loads it before the runtime starts.
std::filesystem::path Services::getUserDataDirectory(std::string_view identifier) {
    char* root = haylen_js_user_data_root();
    std::filesystem::path folder(root);
    std::free(root);
    return folder / std::string(identifier);
}

void Services::persistUserData() {
    haylen_js_persist();
}

// The user data of a page belongs to the one tab of the site that holds its lock, which the page takes before the runtime starts.
std::string Services::getUserDataRefusal() {
    char* refusal = haylen_js_user_data_refusal();
    std::string sentence(refusal);
    std::free(refusal);
    return sentence;
}

// The page loads the database of each app group of the app before the app starts, under a lock that one tab of the site holds at a time.
std::filesystem::path Services::getAppGroupFolder(std::string_view group) {
    char* refusal = haylen_js_app_group_refusal(std::string(group).c_str());
    std::string sentence(refusal);
    std::free(refusal);
    if (!sentence.empty()) {
        throw core::ContractError(HAYLEN_RESULT_DENIED, sentence);
    }

    return std::filesystem::path("/groups") / std::string(group);
}

// The canvas is the window, and the page gives it no desktop.
math::Rect2D Services::getWindowFrame() {
    return {0.0F, 0.0F, NativeWindow::getFramebufferSize().x / NativeWindow::getScale(), NativeWindow::getFramebufferSize().y / NativeWindow::getScale()};
}

math::Insets Services::getSafeAreaInsets() {
    std::array<float, 4> insets{};
    haylen_js_safe_area(insets.data());
    return {.left = insets[0], .top = insets[1], .right = insets[2], .bottom = insets[3]};
}

Orientation Services::getOrientation() {
    return static_cast<Orientation>(haylen_js_orientation());
}

// The status bar of a phone belongs to the browser, which shows it above the page.
void Services::setStatusBar(Window::StatusBar) {}

// The navigation bar of a phone belongs to the system, which shows it below the browser.
void Services::setNavigationBarVisible(bool) {}

// A page has no say over the swipes that the system and the browser take at the edges of the screen.
void Services::setSystemGestures(Window::SystemGestures) {}

float Services::getStatusBarHeight() {
    return 0.0F;
}

// The page reads the segments of the viewport, which a browser splits at the fold of the device, and the posture of the device.
std::optional<Fold> Services::getFold() {
    std::array<float, 8> values{};
    if (haylen_js_fold(values.data()) == 0) {
        return std::nullopt;
    }

    return Fold{.bounds = math::Rect2D::fromMinMax({values[0], values[1]}, {values[2], values[3]}), .axis = values[4] != 0.0F ? Fold::Axis::Vertical : Fold::Axis::Horizontal, .state = values[5] != 0.0F ? Fold::State::HalfOpened : Fold::State::Flat, .separating = values[6] != 0.0F, .occluding = values[7] != 0.0F};
}

// Browsers tell the insets that cutouts take through `env(safe-area-inset-*)`, never the shapes of the cutouts.
void Services::getCutouts(std::vector<math::Rect2D>& cutouts) {
    cutouts.clear();
}

// Browsers limit what pages learn about the device on purpose, so most values stay empty, and the page reads the rest before the runtime starts.
SystemInfo Services::getSystemInfo() {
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
bool Services::isTreeWanted() noexcept {
    return true;
}

void Services::showTree(const std::shared_ptr<const AccessibilityElements>& elements, const AccessibilityElements::Changes& changes) {
    const std::vector<std::byte> records = elements->write(changes);
    haylen_js_update_accessibility(records.data(), records.size());
}

// Every output of a page shows in a window of the page, which keeps a mirror of the GUIs on the output over its canvas.
bool Services::isOutputTreeWanted(std::uint32_t) noexcept {
    return true;
}

void Services::showOutputTree(std::uint32_t output, const std::shared_ptr<const AccessibilityElements>& elements, const AccessibilityElements::Changes& changes) {
    const std::vector<std::byte> records = elements->write(changes);
    haylen_js_update_output_accessibility(static_cast<int>(output), records.data(), records.size());
}

void Services::announce(std::string_view text, bool interrupt) {
    haylen_js_announce(std::string(text).c_str(), interrupt ? 1 : 0);
}

// The page reads the controllers itself in the Worker mode and posts them to the worker, and SDL reads them through the Gamepad API on the page.
void Services::pollGamepads(std::span<input::GamepadState> states) {
    if (worker::Runtime* runtime = worker::Runtime::find()) {
        runtime->getGamepads().poll(states);
        return;
    }

    sdl::Runtime::pollGamepads(states);
}

void Services::rumbleGamepad(std::size_t slot, const Rumble& rumble) {
    if (worker::Runtime* runtime = worker::Runtime::find()) {
        if (const std::optional<std::size_t> browserIndex = runtime->getGamepads().getIndex(slot)) {
            haylen_js_rumble_gamepad(static_cast<int>(*browserIndex), rumble.low, rumble.high, rumble.duration);
        }

        return;
    }

    sdl::Runtime::rumbleGamepad(slot, rumble);
}

// The Gamepad API tells pages nothing of the motion sensors of controllers in the Worker mode.
void Services::setGamepadMotion(input::GamepadMotion::Sensors sensors) {
    if (worker::Runtime::find() != nullptr) {
        return;
    }

    sdl::Runtime::setGamepadMotion(sensors);
}

// The page opens a window of the browser on the screen of the output and hands its canvas to the WebGPU device, on the page or in the worker of the Worker mode.
std::string Services::openOutput(Outputs& webOutputs, std::uint32_t number, std::string_view display, const Output::Options& options) {
    worker::Runtime* runtime = worker::Runtime::find();
    const int sampleCount = runtime != nullptr ? runtime->getWindow().getSampleCount() : sdl::Runtime::find()->getWindow().getSampleCount();
    if (getGraphicsApi() != gpu::Api::WebGpu) {
        return "A WebGL2 context draws only into its own canvas, so the page shows outputs on other screens only through WebGPU.";
    }

    webOutputs.open(number, display, options, sampleCount);
    return {};
}

gpu::Api Services::getGraphicsApi() {
    worker::Runtime* runtime = worker::Runtime::find();
    return runtime != nullptr ? runtime->getWindow().getApi() : sdl::Runtime::find()->getWindow().getApi();
}

std::unique_ptr<NativeVideoDecoder> Services::openVideo(std::shared_ptr<io::PackageReader> file, std::string_view path) {
    return std::make_unique<VideoDecoder>(*file, path);
}

} // namespace haylen::platform::web
