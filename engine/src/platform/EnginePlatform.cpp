#include "platform/EnginePlatform.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <exception>
#include <format>
#include <span>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

#include "core/EngineState.hpp"
#include "haylen/core/Log.hpp"
#include "haylen/graphics/FrameComposer.hpp"
#include "haylen/graphics/ScreenCanvas.hpp"
#include "haylen/graphics/Viewport.hpp"
#include "haylen/input/GamepadMotion.hpp"
#include "haylen/input/GamepadState.hpp"
#include "haylen/platform/Accessibility.hpp"
#include "haylen/platform/Bridge.hpp"
#include "haylen/platform/Displays.hpp"
#include "haylen/platform/Outputs.hpp"
#include "haylen/platform/Screens.hpp"
#include "haylen/platform/ScreensClient.hpp"
#include "haylen/platform/System.hpp"
#include "haylen/platform/SystemStateClient.hpp"
#include "haylen/platform/Window.hpp"
#include "haylen/platform/native/NativeApi.hpp"
#include "platform/BridgeRelay.hpp"
#include "platform/ContractBuffers.hpp"
#include "platform/ContractGamepads.hpp"
#include "platform/Host.hpp"
#include "platform/LinkRelay.hpp"
#include "platform/RuntimeServices.hpp"
#include "platform/ScreenRelay.hpp"
#include "plugins/ViewportPlugin.hpp"

namespace haylen::platform {

EnginePlatform::EnginePlatform(core::Engine& owner, core::EngineState& engineState) : engine(owner), state(engineState), nativeCalls(RuntimeServices::find<NativeCallsClient>(engineState.host.getKernel())), gamepads(RuntimeServices::find<GamepadsClient>(engineState.host.getKernel())), platformOutputs(RuntimeServices::find<OutputsClient>(engineState.host.getKernel())), options(engineState.config.lifecycle), reservedInsets(engineState.host.getReservedInsets()), safeAreaSimulation(engineState.config.debug.safeArea), foldSimulation(engineState.config.debug.fold), windowAttached(engineState.host.getLaunchReason() == Host::kWindowLaunchReason), backgroundAudioService(RuntimeServices::find<BackgroundAudioClient>(engineState.host.getKernel())), backgroundAudioDeclared(!backgroundAudioService.isPresent() || backgroundAudioService.isDeclared()), backgroundAudio(backgroundAudioDeclared) {
    Host& host = state.host;
    backgroundAudioService.setEnabled(backgroundAudio);

    // clang-format off
    bridge = std::make_unique<Bridge>(
        [this](std::uint64_t id, std::string_view method, std::string_view params, std::span<const std::vector<std::byte>> buffers, std::span<const varn::dataview::DataView> views) {
            dispatchNative(id, method, params, buffers, views);
        },
        [this](std::uint64_t id, std::string_view method) {
            cancelNative(id, method);
        });
    // clang-format on

    system = std::make_unique<System>(host, state.events, state.graphics->getAdapterName());
    gamepadMotion = std::make_unique<input::GamepadMotion>(gamepads);
    displays = std::make_unique<Displays>(RuntimeServices::require<SystemDisplaysClient>(host.getKernel()), state.events);
    outputs = std::make_unique<Outputs>(platformOutputs, *displays, *state.graphics, state.events);
    accessibility = std::make_unique<Accessibility>(state.events, RuntimeServices::find<AccessibilityClient>(host.getKernel()), RuntimeServices::require<SystemStateClient>(host.getKernel()));
    screens = std::make_unique<Screens>(RuntimeServices::find<ScreensClient>(host.getKernel()), *bridge, [this] { return appState; });
}

EnginePlatform::~EnginePlatform() = default;

void EnginePlatform::readWindow() {
    Host& host = state.host;
    fullscreen = host.isFullscreen();
    windowPosition = host.getFrame().getPosition();
    orientation = host.getOrientation();
    fold = getFold();
}

// Every start applies the window options of haylen.json again, so an app that restarts from its package gets the window it asks for, with the mouse, the cursor and the keyboard as a new window has them. The position only applies when the window opens, so a restart leaves the window where the player moved it.
void EnginePlatform::applyWindowOptions() {
    const core::AppConfig::Window& window = state.config.window;
    Host& host = state.host;
    const DesktopClient::Limits limits = host.getWindowLimits();
    reportWindowLimits(window, limits);
    host.setTransparent(window.transparent && host.canBeTransparent());
    host.setResizable(window.resizable);
    host.setDecorated(window.decorated);
    host.setAlwaysOnTop(window.alwaysOnTop && !limits.choosesLevels);
    host.setShowInTaskbar(window.showInTaskbar || limits.listsEveryWindow);
    host.setFocusable(window.focusable);
    host.setStatusBar(window.statusBar);
    host.setSystemGestures(window.systemGestures);
    platformOutputs.setExternalDisplays(window.externalDisplays);

    // clang-format off
    host.setKeepScreenOn(window.keepScreenOn, [](const SystemAnswer& answer) {
        if (answer.state != SystemAnswer::State::Granted) {
            core::Log::warning("The screen follows the settings of the system instead of the \"window.keepScreenOn\" of \"haylen.json\". {}", answer.message);
        }
    });
    // clang-format on

    host.setFrameRate(window.frameRate);
    host.setMaxPixelDensity(window.maxPixelDensity);
    statusBarColor = window.statusBarColor;
    host.setMousePassthrough(window.mousePassthrough ? Window::Passthrough::Whole : Window::Passthrough::Off, {});

    // Every platform grants the mode `Normal`, so the mouse goes free without an answer.
    host.setMouseMode(Window::MouseMode::Normal, {});
    host.setCursor(Window::Cursor::Default);
    host.setKeyboardVisible(false);
}

// The window opens with every other option, and the log names once at every start what the window system keeps to itself, while a call of the app for one of them raises the reason.
void EnginePlatform::reportWindowLimits(const core::AppConfig::Window& window, const DesktopClient::Limits& limits) {
    std::vector<std::string> reasons;
    std::vector<std::string> keys;
    if (window.position && limits.placesWindows) {
        reasons.emplace_back("places every window itself");
        keys.emplace_back("\"window.position\"");
    }

    if (window.alwaysOnTop && limits.choosesLevels) {
        reasons.emplace_back("keeps every window at the level it chooses");
        keys.emplace_back("\"window.alwaysOnTop\"");
    }

    if (!window.showInTaskbar && limits.listsEveryWindow) {
        reasons.emplace_back("lists every window in its taskbar");
        keys.emplace_back("\"window.showInTaskbar\"");
    }

    if (keys.empty()) {
        return;
    }

    core::Log::warning("The window system of this session {}, so the window opens without the {} of \"haylen.json\".", joinWords(reasons), joinWords(keys));
}

std::string EnginePlatform::joinWords(std::span<const std::string> words) {
    std::string text = words.front();
    for (std::size_t index = 1; index < words.size(); ++index) {
        text += index + 1 == words.size() ? " and " : ", ";
        text += words[index];
    }

    return text;
}

// The edges that native views reserved since the last frame join the safe area at the start of this one, before the viewport maps it.
void EnginePlatform::beginFrame() {
    refreshReservedInsets();
    applyCover();
    screens->present();
}

void EnginePlatform::publishWindowChanges() {
    Host& host = state.host;
    core::EventBus& events = state.events;
    const bool shown = host.isFullscreen();
    if (shown != fullscreen) {
        fullscreen = shown;
        events.emit(core::Engine::WindowFullscreenChanged{.fullscreen = shown});
    }

    const Orientation reported = host.getOrientation();
    if (reported != orientation) {
        orientation = reported;
        events.emit(core::Engine::WindowOrientationChanged{.orientation = reported});
    }

    safeArea.publish();

    if (std::optional<Fold> current = getFold(); current != fold) {
        fold = current;
        events.emit(core::Engine::WindowFoldChanged{.fold = current});
    }

    if (safeAreaSimulation) {
        safeAreaSimulation->getCutouts(host.getFramebufferSize(), readCutouts);
    } else {
        host.getCutouts(readCutouts);
    }

    if (readCutouts != cutouts) {
        std::swap(readCutouts, cutouts);
        events.emit(core::Engine::WindowCutoutsChanged{.cutouts = cutouts});
    }
}

// A screen that ended in the pump uncovers the app before the code that awaited its answer resumes.
bool EnginePlatform::pump() {
    Displays::takeNews(displayNews);
    for (const Event& news : displayNews) {
        engine.handleEvent(news);
    }

    displayNews.clear();

    const bool refused = outputs->endRefused();
    const bool replied = bridge->pump();
    const bool answered = system->pump();
    publishLinks();
    const bool accessed = accessibility->pump();
    const bool ended = screens->pump();
    applyCover();
    return refused || replied || answered || accessed || ended;
}

void EnginePlatform::receive(const Event& event) {
    if (event.output != 0) {
        receiveOutputEvent(event);
        return;
    }

    Host& host = state.host;
    core::EventBus& events = state.events;
    switch (event.type) {
    case Event::Type::Resized: {
        // The frame on screen no longer fits the window, so a covered app draws it once more. A window without area keeps the size that the app knows, which hears the next size with an area.
        coveredFrameDrawn = false;
        if (hasWindowArea()) {
            const math::Vec2 size = host.getFramebufferSize();
            events.emit(core::Engine::WindowResized{.width = size.x, .height = size.y});
        }

        displays->refreshWindowDisplay();
        break;
    }
    case Event::Type::FocusLost:
        // The releases of what is held go to the window that takes the focus, so nothing stays pressed, also in an app that something else made inactive before.
        focused = false;
        releaseHeldInput();
        events.emit(core::Engine::WindowFocusLost{});
        refreshForegroundState();
        break;
    case Event::Type::FocusGained:
        focused = true;
        events.emit(core::Engine::WindowFocusGained{});
        refreshForegroundState();
        break;
    case Event::Type::Suspended:
        windowSuspended = true;
        setAppState(getWindowState());
        break;
    case Event::Type::Resumed:
        windowSuspended = false;
        setAppState(getWindowState());
        break;
    case Event::Type::WindowAttached:
    case Event::Type::WindowDetached:
        applyWindowAttachment(event.type == Event::Type::WindowAttached);
        break;
    case Event::Type::InterruptionBegan:
        // An interruption of the system, such as a phone call or another app taking the audio focus, makes a foreground app inactive until it ends.
        interrupted = true;
        refreshForegroundState();
        events.emit(core::Engine::InterruptionBegan{});
        break;
    case Event::Type::InterruptionEnded:
        interrupted = false;
        refreshForegroundState();
        events.emit(core::Engine::InterruptionEnded{});
        break;
    case Event::Type::AudioServicesReset:
        events.emit(core::Engine::AudioServicesReset{});
        break;
    case Event::Type::KeyboardChanged:
        publishKeyboard(event.keyboardFrame);
        break;
    case Event::Type::TextEdited:
        state.appTextField.receive(event.textEdit);
        break;
    case Event::Type::WindowMoved: {
        // Platforms report every step of a move, and the app hears each new position once.
        const math::Vec2 position = host.getFrame().getPosition();
        if (position != windowPosition) {
            windowPosition = position;
            events.emit(core::Engine::WindowMoved{.x = position.x, .y = position.y});
        }

        displays->refreshWindowDisplay();
        break;
    }
    case Event::Type::DisplaysChanged:
        displays->refresh();
        outputs->followDisplays();
        if (windowSuspended || !windowAttached) {
            setAppState(getSuspendedState());
        }

        break;
    case Event::Type::NetworkChanged: {
        // The first report publishes the state the app starts in, and later reports publish only changes.
        const core::Engine::NetworkState reported = event.online ? core::Engine::NetworkState::Online : core::Engine::NetworkState::Offline;
        if (reported != network) {
            network = reported;
            if (event.online) {
                events.emit(core::Engine::NetworkOnline{});
            } else {
                events.emit(core::Engine::NetworkOffline{});
            }
        }

        break;
    }
    case Event::Type::QuitRequested:
        events.emit(core::Engine::AppQuitRequested{});
        break;
    case Event::Type::LowMemory:
        // The GPU device gives back what it holds for later once the assets and the listeners of the app released what they could.
        state.assets->releaseUnused();
        events.emit(core::Engine::AppLowMemory{.level = event.memoryLevel});
        state.graphics->trim();
        break;
    default:
        break;
    }
}

// The reports and the pointers of outputs on other displays belong to the outputs, apart from the input of the window.
void EnginePlatform::receiveOutputEvent(const Event& event) {
    if (event.type == Event::Type::OutputChanged) {
        outputs->refresh(event.output);
        return;
    }

    outputs->receiveInput(event);
}

// The keyboard frame reaches the app in design units, like the safe area. Every empty frame is the same hidden keyboard, wherever the platform places it.
void EnginePlatform::publishKeyboard(const math::Rect& value) {
    const math::Rect frame = value.isEmpty() ? math::Rect{} : value;
    if (frame == keyboardFrame) {
        return;
    }

    keyboardFrame = frame;
    if (frame.isEmpty()) {
        state.events.emit(core::Engine::KeyboardHidden{});
        return;
    }

    const graphics::Viewport& viewport = engine.getService<graphics::Viewport>();
    const math::Rect area = math::Rect::fromMinMax(viewport.toDesign(frame.getMin()), viewport.toDesign(frame.getMax()));
    state.events.emit(core::Engine::KeyboardShown{.x = area.x, .y = area.y, .width = area.width, .height = area.height});
}

void EnginePlatform::setAppState(core::Engine::AppState value) {
    if (appState == value) {
        return;
    }

    const core::Engine::AppState previous = appState;
    const bool wasHalted = isHalted();
    appState = value;

    // Leaving the foreground releases held input, including on-screen controls, and suspends audio unless the app plays in the background, and coming back skips the time the app was away. The platform may have dropped the surface of an app in the background, so a covered app draws its frame again when it comes back.
    if (value != core::Engine::AppState::Active) {
        releaseHeldInput();
    }

    if (value == core::Engine::AppState::Background && !backgroundAudio) {
        state.audio->suspend();
    }

    if (previous == core::Engine::AppState::Background) {
        backgroundSilent = false;
        state.audio->resume();
        state.clock.skipNextDelta();
        coveredFrameDrawn = false;
    }

    if (wasHalted && !isHalted()) {
        state.clock.skipNextDelta();
    }

    applyStateMute();

    switch (value) {
    case core::Engine::AppState::Active:
        state.events.emit(core::Engine::AppActive{});
        break;
    case core::Engine::AppState::Inactive:
        state.events.emit(core::Engine::AppInactive{});
        break;
    case core::Engine::AppState::Background:
        // The platform may end an app in the background without warning, so what the app just saved becomes durable now, also when a listener of the event failed. A storage that the platform keeps from the app holds nothing to save.
        try {
            state.events.emit(core::Engine::AppBackground{});
        } catch (...) {
            flushUserData();
            throw;
        }

        flushUserData();
        break;
    }
}

void EnginePlatform::releaseHeldInput() {
    state.input.releaseAll();
    state.pointerEmulation.releaseAll();
    state.gestures.cancel();
    state.virtualInput.clear();
    system->stopRumbles();
}

void EnginePlatform::refreshForegroundState() {
    if (appState == core::Engine::AppState::Background) {
        return;
    }

    setAppState(getForegroundState());
}

// An engine that started without a window hears that it has none again when the player replays the state of the platform, which tells the app nothing but sets its state.
void EnginePlatform::applyWindowAttachment(bool attached) {
    if (windowAttached != attached) {
        windowAttached = attached;
        if (plugins::ViewportPlugin* viewport = engine.findService<plugins::ViewportPlugin>()) {
            viewport->remap();
        }
        engine.requestRedraw();
        if (attached) {
            state.events.emit(core::Engine::WindowAttached{});
        } else {
            state.events.emit(core::Engine::WindowDetached{});
        }
    }

    setAppState(getWindowState());
}

// An app without a window, or whose window is in the background, is in the background as `getSuspendedState` tells, and in the foreground otherwise.
core::Engine::AppState EnginePlatform::getWindowState() const noexcept {
    return windowAttached && !windowSuspended ? getForegroundState() : getSuspendedState();
}

// A window in the background leaves the app in the background, unless a display that a plugin provides shows the app, such as a car display while the phone is locked, which keeps the app in the foreground without the input of its window.
core::Engine::AppState EnginePlatform::getSuspendedState() const noexcept {
    return Displays::hasForegroundProvided() ? core::Engine::AppState::Inactive : core::Engine::AppState::Background;
}

// An app in the foreground is active only while its window has the focus, no interruption of the system holds it and no native UI of a plugin covers it, also when it comes back from the background.
core::Engine::AppState EnginePlatform::getForegroundState() const noexcept {
    return focused && !interrupted && !covered ? core::Engine::AppState::Active : core::Engine::AppState::Inactive;
}

// Covered content must never play under native UI, so a cover halts and mutes the app whatever the lifecycle options say. The covers of the platform, of native libraries and the screen of a plugin all count. The app state changes last, because its listeners may fail.
void EnginePlatform::applyCover() {
    const std::optional<ScreenRelay::Screen> screen = ScreenRelay::getShowing();
    hiddenByScreen = screen && screen->opaque;
    const bool coveredNow = state.host.isAppCovered() || NativeApi::isAppCovered() || screen.has_value();
    if (coveredNow == covered) {
        return;
    }

    const bool wasHalted = isHalted();
    covered = coveredNow;
    if (wasHalted && !isHalted()) {
        state.clock.skipNextDelta();
    }

    applyStateMute();
    refreshForegroundState();
}

// The links that opened the app wait until it started, so the listeners of its main script hear the link that launched it. The schemes of the links are those of the app that the process installed, so a link ends a launched app, and the app that launched it hears the link once it starts again.
void EnginePlatform::publishLinks() {
    if (state.applicationPending) {
        return;
    }

    if (engine.isLaunched()) {
        if (LinkRelay::hasLinks()) {
            engine.quit();
        }

        return;
    }

    for (const std::string& url : LinkRelay::take()) {
        state.events.emit(core::Engine::LinkOpened{.url = url});
    }
}

// An app that plays in the background keeps its output there only while a voice plays, so a platform that runs such apps, as iOS does, suspends the app once its sound ended or paused, and a voice that starts again, such as from the controls of the lock screen, brings the output back.
void EnginePlatform::followBackgroundPlayback() {
    if (appState != core::Engine::AppState::Background || !backgroundAudio) {
        return;
    }

    const bool silent = !state.audio->isPlaying();
    if (silent == backgroundSilent) {
        return;
    }

    backgroundSilent = silent;
    if (silent) {
        state.audio->suspend();
        return;
    }

    state.audio->resume();
}

void EnginePlatform::applyStateMute() {
    const bool mute = covered || (options.muteOnFocusLoss && appState != core::Engine::AppState::Active);
    if (mute != state.audio->isOutputMuted()) {
        state.audio->setOutputMuted(mute);
    }
}

void EnginePlatform::flushUserData() {
    storage::UserStorage& files = *state.storage;
    if (files.isAvailable()) {
        files.flush();
    }
}

// The status bar lies over the top of the screen, so its background covers the part of the visible area under it.
void EnginePlatform::paintStatusBar() {
    if (!statusBarColor) {
        return;
    }

    const graphics::Viewport& viewport = engine.getService<graphics::Viewport>();
    const float coveredHeight = state.host.getStatusBarHeight() - viewport.getPixelRect().y;
    if (coveredHeight <= 0.0F) {
        return;
    }

    const math::Rect visible = viewport.getVisibleRect();
    graphics::ScreenCanvas& canvas = engine.getScreenCanvas();
    canvas.begin({});
    canvas.drawRect({visible.x, visible.y, visible.width, coveredHeight / viewport.getPixelsPerUnit().y}, *statusBarColor);
}

void EnginePlatform::presentOutputs(graphics::FrameComposer& composer) {
    for (const std::shared_ptr<Output>& output : outputs->getAll()) {
        if (output->getSurface() != 0) {
            composer.present(output->getTarget(), output->getSurface(), output->getSurfaceSize(), output->getClearColor());
        }
    }
}

void EnginePlatform::markFrameDrawn() noexcept {
    coveredFrameDrawn = covered;
}

// The player reaches the buttons of the error screen with the mouse, also when the app hid, locked or confined it.
void EnginePlatform::reportError(const core::Json& record) {
    state.host.setMouseMode(Window::MouseMode::Normal, {});
    reportToNativeParts(nativeCalls, record);
    NativeApi::reportError(record);
}

// Script errors may quote bytes that are not UTF-8, which reach the native parts replaced instead of failing the report.
void EnginePlatform::reportToNativeParts(const NativeCallsClient& calls, const core::Json& report) {
    if (!calls.isPresent()) {
        return;
    }

    const std::string text = report.dump(-1, ' ', false, core::Json::error_handler_t::replace);
    calls.reportError(text);
}

// Handlers that native libraries register through the C interface answer before the handlers of the platform, and a platform without native parts of plugins answers every other call as it is made.
void EnginePlatform::dispatchNative(std::uint64_t id, std::string_view method, std::string_view params, std::span<const std::vector<std::byte>> buffers, std::span<const varn::dataview::DataView> views) {
    if (NativeApi::dispatch(id, method, params, buffers)) {
        return;
    }

    if (!nativeCalls.isPresent()) {
        BridgeRelay::resolve(id, false, core::Json{{"message", std::format("No native handler is registered for \"{}\".", method)}, {"code", "noHandler"}}.dump());
        return;
    }

    const std::vector<HaylenBytes> callBuffers = ContractBuffers::toC(buffers);
    const std::vector<varn_dataview*> callViews = ContractBuffers::toC(views);
    nativeCalls.dispatch({.id = id, .method = method, .params = params, .buffers = callBuffers, .views = callViews});
}

void EnginePlatform::cancelNative(std::uint64_t id, std::string_view method) {
    if (!NativeApi::cancel(id, method) && nativeCalls.isPresent()) {
        nativeCalls.cancel(id);
    }
}

// The services of the platform go once their replies can no longer reach the app, and the rumbles of the gamepads stop before the system goes.
void EnginePlatform::shutdown() {
    screens.reset();
    bridge.reset();
    accessibility.reset();
    system->stopRumbles();
    system.reset();
    gamepadMotion->clear();
    outputs.reset();
    displays.reset();
}

bool EnginePlatform::canDraw() const noexcept {
    return appState != core::Engine::AppState::Background && isTakingFrames() && !hiddenByScreen && !(covered && coveredFrameDrawn) && hasWindowArea();
}

bool EnginePlatform::hasWindowArea() const noexcept {
    const math::Vec2 framebuffer = state.host.getFramebufferSize();
    return !windowAttached || (framebuffer.x >= 1.0F && framebuffer.y >= 1.0F);
}

bool EnginePlatform::isTakingFrames() const noexcept {
    return state.host.isTakingFrames();
}

bool EnginePlatform::isWindowShown() const noexcept {
    return windowAttached && !windowSuspended;
}

bool EnginePlatform::isFrameTransparent() const noexcept {
    return state.host.isFrameTransparent();
}

bool EnginePlatform::isHalted() const noexcept {
    return covered || (appState == core::Engine::AppState::Background && options.pauseOnBackground) || (appState == core::Engine::AppState::Inactive && options.pauseOnFocusLoss);
}

bool EnginePlatform::isHidden() const noexcept {
    return appState == core::Engine::AppState::Background;
}

bool EnginePlatform::isAppCovered() const noexcept {
    return covered;
}

core::Engine::AppState EnginePlatform::getAppState() const noexcept {
    return appState;
}

core::Engine::NetworkState EnginePlatform::getNetworkState() const noexcept {
    return network;
}

bool EnginePlatform::isWindowAttached() const noexcept {
    return windowAttached;
}

std::string_view EnginePlatform::getLaunchReason() const noexcept {
    return state.host.getLaunchReason();
}

const core::AppConfig::Lifecycle& EnginePlatform::getOptions() const noexcept {
    return options;
}

void EnginePlatform::setOptions(const core::AppConfig::Lifecycle& value) {
    const bool wasHalted = isHalted();
    options = value;
    if (wasHalted && !isHalted()) {
        state.clock.skipNextDelta();
    }

    applyStateMute();
}

// The output of an app in the background follows the change at once: it stops when the sound may no longer play there, and plays again in the next frame when a voice plays.
void EnginePlatform::setBackgroundAudio(bool value) {
    if (value && !backgroundAudioDeclared) {
        throw std::invalid_argument("The app plays in the background only when it declares that to the system, with the mode \"audio\" of \"UIBackgroundModes\" in its \"Info.plist\" on Apple platforms and a service of the type \"mediaPlayback\" in its manifest on Android, which a plugin that plays in the background brings.");
    }

    if (value == backgroundAudio) {
        return;
    }

    backgroundAudio = value;
    backgroundAudioService.setEnabled(value);

    if (appState != core::Engine::AppState::Background) {
        return;
    }

    backgroundSilent = value;
    if (!value) {
        state.audio->suspend();
    }
}

bool EnginePlatform::isBackgroundAudio() const noexcept {
    return backgroundAudio;
}

void EnginePlatform::setSafeAreaSimulation(std::optional<SafeAreaSimulation> value) {
    safeAreaSimulation = std::move(value);
}

const std::optional<SafeAreaSimulation>& EnginePlatform::getSafeAreaSimulation() const noexcept {
    return safeAreaSimulation;
}

std::optional<Fold> EnginePlatform::getFold() const {
    const Host& host = state.host;
    if (foldSimulation) {
        return foldSimulation->getFold(host.getFramebufferSize(), host.getDpiScale());
    }

    return host.getFold();
}

void EnginePlatform::setFoldSimulation(std::optional<FoldSimulation> value) {
    foldSimulation = std::move(value);
}

const std::optional<FoldSimulation>& EnginePlatform::getFoldSimulation() const noexcept {
    return foldSimulation;
}

std::span<const math::Rect> EnginePlatform::getCutouts() const noexcept {
    return cutouts;
}

const math::Insets& EnginePlatform::getReservedInsets() const noexcept {
    return reservedInsets;
}

void EnginePlatform::refreshReservedInsets() {
    reservedInsets = state.host.getReservedInsets();
}

// The screen edges that native views reserve widen the safe area of the device, or the simulated one, edge by edge. An app without a window lays out at the size of its design, which nothing of the screen covers.
math::Insets EnginePlatform::getSafeAreaInsets() const {
    if (!windowAttached) {
        return {};
    }

    const Host& host = state.host;
    const math::Insets device = safeAreaSimulation ? safeAreaSimulation->getInsets(host.getFramebufferSize(), host.getDpiScale()) : host.getSafeAreaInsets();
    return {.left = std::max(device.left, reservedInsets.left), .top = std::max(device.top, reservedInsets.top), .right = std::max(device.right, reservedInsets.right), .bottom = std::max(device.bottom, reservedInsets.bottom)};
}

SafeAreaService& EnginePlatform::getSafeArea() noexcept {
    return safeArea;
}

std::vector<AppPlugin> EnginePlatform::getAppPlugins() const {
    const std::vector<std::string> loaded = getNativePlugins();
    std::vector<AppPlugin> all = AppPlugin::readAll(*state.package, state.config.plugins);
    for (AppPlugin& plugin : all) {
        plugin.native = std::ranges::binary_search(loaded, plugin.id);
    }

    return all;
}

std::vector<std::string> EnginePlatform::getNativePlugins() const {
    std::vector<std::string> ids = NativeApi::getPlugins();
    if (nativeCalls.isPresent()) {
        for (const HaylenString id : nativeCalls.getPlugins().ids) {
            ids.emplace_back(core::ContractValues::fromC(id));
        }
    }

    std::ranges::sort(ids);
    ids.erase(std::ranges::unique(ids).begin(), ids.end());
    return ids;
}

void EnginePlatform::setStatusBarColor(std::optional<math::Color> value) noexcept {
    statusBarColor = value;
}

std::optional<math::Color> EnginePlatform::getStatusBarColor() const noexcept {
    return statusBarColor;
}

void EnginePlatform::setBackLeavesApp(bool value) noexcept {
    backLeavesApp = value;
}

bool EnginePlatform::canBackLeaveApp() const noexcept {
    return backLeavesApp;
}

Bridge& EnginePlatform::getBridge() noexcept {
    return *bridge;
}

System& EnginePlatform::getSystem() noexcept {
    return *system;
}

Displays& EnginePlatform::getDisplays() noexcept {
    return *displays;
}

Outputs& EnginePlatform::getOutputs() noexcept {
    return *outputs;
}

Accessibility& EnginePlatform::getAccessibility() noexcept {
    return *accessibility;
}

Screens& EnginePlatform::getScreens() noexcept {
    return *screens;
}

input::GamepadMotion& EnginePlatform::getGamepadMotion() noexcept {
    return *gamepadMotion;
}

void EnginePlatform::pollGamepads(std::span<input::GamepadState> states) {
    ContractGamepads::read(gamepads.poll(), states);
}

} // namespace haylen::platform
