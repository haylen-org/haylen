#include "platform/EnginePlatform.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <exception>
#include <format>
#include <numbers>
#include <optional>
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
#include "haylen/platform/Accessibility.hpp"
#include "haylen/platform/Bridge.hpp"
#include "haylen/platform/BridgeHandlerClient.hpp"
#include "haylen/platform/BridgeHandlersClient.hpp"
#include "haylen/platform/Displays.hpp"
#include "haylen/platform/Outputs.hpp"
#include "haylen/platform/Screens.hpp"
#include "haylen/platform/ScreensClient.hpp"
#include "haylen/platform/System.hpp"
#include "haylen/platform/SystemStateClient.hpp"
#include "haylen/platform/Window.hpp"
#include "platform/ContractBuffers.hpp"
#include "platform/FileUrl.hpp"
#include "platform/NativeEventForwarder.hpp"
#include "platform/NativeOverlays.hpp"
#include "platform/NativeRepliesService.hpp"
#include "platform/ProvidedDisplays.hpp"
#include "platform/RuntimeServices.hpp"
#include "platform/ScreenOpenersService.hpp"
#include "platform/ScreenRelay.hpp"
#include "platform/SystemStateService.hpp"

namespace haylen::platform {

EnginePlatform::EnginePlatform(core::Engine& owner, core::EngineState& engineState) : engine(owner), state(engineState), nativeCalls(RuntimeServices::find<NativeCallsClient>(engineState.services)), platformOutputs(RuntimeServices::find<OutputsClient>(engineState.services)), desktop(RuntimeServices::find<DesktopClient>(engineState.services)), options(engineState.config.lifecycle), reservedInsets(engineState.nativeOverlays.getReservedInsets()), safeAreaSimulation(engineState.config.debug.safeArea), foldSimulation(engineState.config.debug.fold), windowAttached(engineState.launchReason == core::Engine::kWindowLaunchReason), backgroundAudioService(RuntimeServices::find<BackgroundAudioClient>(engineState.services)), backgroundAudioDeclared(!backgroundAudioService.isPresent() || backgroundAudioService.isDeclared()), backgroundAudio(backgroundAudioDeclared) {
    core::Kernel& kernel = state.kernel;
    backgroundAudioService.setEnabled(backgroundAudio);

    // clang-format off
    bridge = std::make_unique<Bridge>(
        state.nativeReplies.getBridgeRelay(),
        [this](std::uint64_t id, std::string_view method, std::string_view params, std::span<const std::vector<std::byte>> buffers, std::span<const varn::dataview::DataView> views) {
            dispatchNative(id, method, params, buffers, views);
        },
        [this](std::uint64_t id, std::string_view method) {
            cancelNative(id, method);
        });
    // clang-format on

    system = std::make_unique<System>(kernel, *state.jobs, state.events, state.graphics->getAdapterName());
    displays = std::make_unique<Displays>(RuntimeServices::require<SystemDisplaysClient>(kernel), state.providedDisplays, state.events);
    outputs = std::make_unique<Outputs>(platformOutputs, *displays, state.providedDisplays, *state.graphics, state.events);
    accessibility = std::make_unique<Accessibility>(state.events, RuntimeServices::find<AccessibilityClient>(state.services), RuntimeServices::require<SystemStateClient>(kernel), state.config.accessibility.outputMirror);
    screens = std::make_unique<Screens>(RuntimeServices::find<ScreensClient>(state.services), engine, state.nativeReplies.getScreenRelay(), *bridge, [this] { return appState; });
    if (nativeCalls.isPresent()) {
        nativeEvents = std::make_unique<NativeEventForwarder>(state.nativeReplies.getNativeEvents(), state.events, state.types, state.frameQueue, nativeCalls);
    }
}

EnginePlatform::~EnginePlatform() {
    errorMouse.disconnect();
}

void EnginePlatform::readWindow() {
    const Window& window = state.window;
    fullscreen = window.isFullscreen();
    windowPosition = window.getFrame().getPosition();
    orientation = window.getOrientation();
    fold = getFold();
    ambient = window.getAmbient();
}

// Every start applies the window options of haylen.json again, so an app that restarts from its package gets the window it asks for in its own orientation, with the mouse, the cursor and the keyboard as a new window has them. The position only applies when the window opens, so a restart leaves the window where the player moved it.
void EnginePlatform::applyWindowOptions() {
    const core::AppConfig::Window& configured = state.config.window;
    Window& window = state.window;
    const DesktopClient::Limits limits = desktop.getWindowLimits();
    reportWindowLimits(configured, limits);
    window.setTransparent(configured.transparent && window.canBeTransparent());
    window.setResizable(configured.resizable);
    window.setDecorated(configured.decorated);
    window.setAlwaysOnTop(configured.alwaysOnTop && !limits.choosesLevels);
    window.setShowInTaskbar(configured.showInTaskbar || limits.listsEveryWindow);
    window.setFocusable(configured.focusable);
    window.setStatusBar(configured.statusBar);
    window.setNavigationBarVisible(configured.navigationBar);
    window.setSystemGestures(configured.systemGestures);

    // A platform that keeps the orientation of the window itself refuses the lock, and the viewport fits the design of the app into the window there.
    window.lockOrientation(state.config.orientation, {});
    platformOutputs.setExternalDisplays(configured.externalDisplays);

    // clang-format off
    window.setKeepScreenOn(configured.keepScreenOn, [](const SystemAnswer& answer) {
        if (answer.state != SystemAnswer::State::Granted) {
            core::Log::warning("The screen follows the settings of the system instead of the \"window.keepScreenOn\" of \"haylen.json\". {}", answer.message);
        }
    });
    // clang-format on

    window.setFrameRate(configured.frameRate);
    window.setVsync(configured.vsync);
    window.setMaxPixelDensity(configured.maxPixelDensity);
    statusBarColor = configured.statusBarColor;
    window.setMousePassthrough(configured.mousePassthrough, {});

    // Every platform grants the mode `Normal`, so the mouse goes free without an answer.
    window.setMouseMode(Window::MouseMode::Normal, {}, {});
    window.setCursor(Window::Cursor::Default);
    window.setKeyboardVisible(false);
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
    const Window& window = state.window;
    core::EventBus& events = state.events;
    const bool shown = window.isFullscreen();
    if (shown != fullscreen) {
        fullscreen = shown;
        events.emit(core::Engine::WindowFullscreenChanged{.fullscreen = shown});
    }

    const Orientation reported = window.getOrientation();
    if (reported != orientation) {
        orientation = reported;
        events.emit(core::Engine::WindowOrientationChanged{.orientation = reported});
    }

    safeArea.publish();

    if (std::optional<Fold> current = getFold(); current != fold) {
        fold = current;
        events.emit(core::Engine::WindowFoldChanged{.fold = current});
    }

    if (const Ambient current = window.getAmbient(); current != ambient) {
        ambient = current;
        events.emit(core::Engine::AmbientChanged{.active = current.active, .lowBit = current.lowBit, .burnInProtection = current.burnInProtection});
    }

    if (safeAreaSimulation) {
        safeAreaSimulation->getCutouts(window.getFramebufferSize(), readCutouts);
    } else {
        window.getCutouts(readCutouts);
    }

    if (readCutouts != cutouts) {
        std::swap(readCutouts, cutouts);
        events.emit(core::Engine::WindowCutoutsChanged{.cutouts = cutouts});
    }
}

// A screen that ended in the pump uncovers the app before the code that awaited its answer resumes.
bool EnginePlatform::pump() {
    state.providedDisplays.takeNews(displayNews);
    for (const Event& news : displayNews) {
        engine.handleEvent(news);
    }

    displayNews.clear();

    const bool refused = outputs->endRefused();
    const bool replied = bridge->pump();
    const bool answered = system->pump();
    publishLinks();
    const bool dropped = publishFileDrops();
    const bool tasks = publishBackgroundTasks();
    const bool accessed = accessibility->pump();
    const bool ended = screens->pump();
    applyCover();
    return refused || replied || answered || dropped || tasks || accessed || ended;
}

void EnginePlatform::receive(const Event& event) {
    if (event.output != 0) {
        receiveOutputEvent(event);
        return;
    }

    const Window& window = state.window;
    core::EventBus& events = state.events;
    switch (event.type) {
    case Event::Type::Resized: {
        // The frame on screen no longer fits the window, so a covered app draws it once more. A window without area keeps the size that the app knows, which hears the next size with an area.
        coveredFrameDrawn = false;
        if (hasWindowArea()) {
            const math::Vec2 size = window.getFramebufferSize();
            events.emit(core::Engine::WindowResized{.width = size.x, .height = size.y});
        }

        displays->refreshWindowDisplay();
        break;
    }
    case Event::Type::FocusLost:
        // The input plugin lets go of what is held and stops the rumbles of the gamepads as the app hears the loss, also in an app that something else made inactive before.
        focused = false;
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
    case Event::Type::InterruptionEnded:
        // An interruption takes the sound alone, so an app whose window has the focus stays active and plays on without it.
        events.emit(core::Engine::AudioFocusChanged{.focused = event.type == Event::Type::InterruptionEnded});
        break;
    case Event::Type::AudioServicesReset:
        events.emit(core::Engine::AudioServicesReset{});
        break;
    case Event::Type::KeyboardChanged:
        publishKeyboard(event.keyboardFrame);
        break;
    case Event::Type::WindowMoved: {
        // Platforms report every step of a move, and the app hears each new position once.
        const math::Vec2 position = window.getFrame().getPosition();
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
        // The assets that only dead values of scripts held leave with the ones that nothing holds, and the GPU device gives back what it holds for later once the assets and the listeners of the app released what they could.
        events.emit(core::Engine::MemoryReclaim{});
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
void EnginePlatform::publishKeyboard(const math::Rect2D& value) {
    const math::Rect2D frame = value.isEmpty() ? math::Rect2D{} : value;
    if (frame == keyboardFrame) {
        return;
    }

    keyboardFrame = frame;
    if (frame.isEmpty()) {
        state.events.emit(core::Engine::KeyboardHidden{});
        return;
    }

    const graphics::Viewport& viewport = engine.getService<graphics::Viewport>();
    const math::Rect2D area = math::Rect2D::fromMinMax(viewport.toDesign(frame.getMin()), viewport.toDesign(frame.getMax()));
    state.events.emit(core::Engine::KeyboardShown{.x = area.x, .y = area.y, .width = area.width, .height = area.height});
}

void EnginePlatform::setAppState(core::Engine::AppState value) {
    if (appState == value) {
        return;
    }

    const core::Engine::AppState previous = appState;
    const bool wasHalted = isHalted();
    appState = value;

    // The input plugin lets go of what is held and stops the rumbles of the gamepads and the audio plugin stops the output as the app hears that it left the foreground. Coming back skips the time the app was away. The platform may have dropped the surface of an app in the background, so a covered app draws its frame again when it comes back.
    if (previous == core::Engine::AppState::Background) {
        state.clock.skipNextDelta();
        coveredFrameDrawn = false;
    }

    if (wasHalted && !isHalted()) {
        state.clock.skipNextDelta();
    }

    switch (value) {
    case core::Engine::AppState::Active:
        state.events.emit(core::Engine::AppActive{});
        break;
    case core::Engine::AppState::Inactive:
        state.events.emit(core::Engine::AppInactive{});
        break;
    case core::Engine::AppState::Background:
        state.events.emit(core::Engine::AppBackground{});
        break;
    }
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
    return state.providedDisplays.hasForeground() ? core::Engine::AppState::Inactive : core::Engine::AppState::Background;
}

// An app in the foreground is active only while its window has the focus and no native UI of a plugin covers it, also when it comes back from the background.
core::Engine::AppState EnginePlatform::getForegroundState() const noexcept {
    return focused && !covered ? core::Engine::AppState::Active : core::Engine::AppState::Inactive;
}

// Covered content must never play under native UI, so a cover halts and mutes the app whatever the lifecycle options say. The covers of the platform, of the engine parts of plugins and the screen of a plugin all count. The app state changes last, because its listeners may fail.
void EnginePlatform::applyCover() {
    const std::optional<ScreenRelay::Screen> screen = state.nativeReplies.getScreenRelay().getShowing();
    hiddenByScreen = screen && screen->opaque;
    const bool coveredNow = state.nativeOverlays.isAppCovered() || screen.has_value();
    if (coveredNow == covered) {
        return;
    }

    const bool wasHalted = isHalted();
    covered = coveredNow;
    if (wasHalted && !isHalted()) {
        state.clock.skipNextDelta();
    }

    refreshForegroundState();
}

// The links that opened the app wait until it started, so the listeners of its main script hear the link that launched it. The schemes of the links are those of the app that the process installed, so a link ends a launched app, and the app that launched it hears the link once it starts again. A file of a type that the app declares travels as its `file` URL and reaches the app as `fileOpened`.
void EnginePlatform::publishLinks() {
    if (state.applicationPending) {
        return;
    }

    if (engine.isLaunched()) {
        if (state.systemState.getLinks().hasLinks()) {
            engine.quit();
        }

        return;
    }

    for (const std::string& url : state.systemState.getLinks().take()) {
        const std::optional<std::string> path = FileUrl::toPath(url);
        if (!path.has_value()) {
            state.events.emit(core::Engine::LinkOpened{.url = url});
            continue;
        }

        const std::string name = path->substr(path->find_last_of('/') + 1);
        state.events.emit(core::Engine::FileOpened{.path = *path, .name = name});
    }
}

// The files, and where the person drags them, belong to the app that plays, also one that another app launched, and wait until it started.
bool EnginePlatform::publishFileDrops() {
    if (state.applicationPending) {
        return false;
    }

    const std::vector<FileDropRelay::News> news = state.systemState.getFileDrops().take();
    for (const FileDropRelay::News& entry : news) {
        const FileDropRelay::Drop& drop = entry.drop;
        if (entry.kind == FileDropRelay::News::Kind::Moved) {
            draggedTo = engine.getService<graphics::Viewport>().toDesign(drop.position);
        }

        if (entry.kind != FileDropRelay::News::Kind::Dropped) {
            state.events.emit(core::Engine::FilesDragged{.x = draggedTo.x, .y = draggedTo.y, .over = entry.kind == FileDropRelay::News::Kind::Moved});
            continue;
        }

        std::vector<core::Engine::FilesDropped::File> files;
        files.reserve(drop.paths.size());
        for (const std::string& path : drop.paths) {
            files.push_back({.path = path, .name = std::string_view(path).substr(path.find_last_of('/') + 1)});
        }

        const math::Vec2 point = engine.getService<graphics::Viewport>().toDesign(drop.position);
        state.events.emit(core::Engine::FilesDropped{.files = files, .x = point.x, .y = point.y});
    }

    return !news.empty();
}

// A task that ran past its seconds ends in the frame that finds it, whether or not the app started. The app hears the tasks that started and ended once it started, so the listeners of its first script hear the task that started it, and an engine that starts while tasks last hears each of them start.
bool EnginePlatform::publishBackgroundTasks() {
    if (state.embedded) {
        return false;
    }

    core::BackgroundTasks& tasks = state.kernel.getBackgroundTasks();
    tasks.endOverdue();
    const std::uint64_t revision = tasks.getRevision();
    if (state.applicationPending || revision == backgroundRevision) {
        return false;
    }

    backgroundRevision = revision;
    tasks.read(readBackgroundTasks);
    for (const core::BackgroundTasks::Running& heard : backgroundTasks) {
        if (std::ranges::find(readBackgroundTasks, heard.id, &core::BackgroundTasks::Running::id) != readBackgroundTasks.end()) {
            continue;
        }

        const core::BackgroundTasks::End reason = tasks.findEnd(heard.id).value_or(core::BackgroundTasks::End::Expired);
        state.events.emit(core::Engine::BackgroundTaskEnded{.task = heard.id, .name = heard.name, .reason = reason});
    }

    for (const core::BackgroundTasks::Running& running : readBackgroundTasks) {
        if (std::ranges::find(backgroundTasks, running.id, &core::BackgroundTasks::Running::id) == backgroundTasks.end()) {
            state.events.emit(core::Engine::BackgroundTaskStarted{.task = running.id, .name = running.name, .seconds = running.seconds});
        }
    }

    std::swap(backgroundTasks, readBackgroundTasks);
    return true;
}

// The status bar lies over the top of the screen, so its background covers the part of the visible area under it.
void EnginePlatform::paintStatusBar() {
    if (!statusBarColor) {
        return;
    }

    const graphics::Viewport& viewport = engine.getService<graphics::Viewport>();
    const float coveredHeight = state.window.getStatusBarHeight() - viewport.getPixelRect().y;
    if (coveredHeight <= 0.0F) {
        return;
    }

    const math::Rect2D visible = viewport.getVisibleRect();
    graphics::ScreenCanvas& canvas = engine.getScreenCanvas();
    canvas.begin({});
    canvas.drawRect({visible.x, visible.y, visible.width, coveredHeight / viewport.getPixelsPerUnit().y}, *statusBarColor);
}

void EnginePlatform::presentOutputs(graphics::FrameComposer& composer) {
    for (const std::shared_ptr<Output>& output : outputs->getAll()) {
        if (output->getSurface() != 0) {
            composer.present(output->getTarget(), output->getSurface(), output->getSurfaceSize(), output->getClearColor(), false);
        }
    }
}

void EnginePlatform::markFrameDrawn() noexcept {
    coveredFrameDrawn = covered;
}

// The player reaches the buttons of the error screen with the mouse, also when the app or a plugin hid, locked or confined it, through the newest request of the mouse, which lasts until the app resumes or the engine ends.
void EnginePlatform::reportError(const core::Json& record) {
    errorMouse.disconnect();
    errorMouse = state.window.addMouseMode(Window::MouseMode::Normal, {}, core::Lifetime(), {});
    reportToPlatform(nativeCalls, record);
}

void EnginePlatform::leaveError() noexcept {
    errorMouse.disconnect();
}

// Script errors may quote bytes that are not UTF-8, which reach the platform replaced instead of failing the report.
void EnginePlatform::reportToPlatform(const NativeCallsClient& calls, const core::Json& report) {
    if (!calls.isPresent()) {
        return;
    }

    const std::string text = report.dump(-1, ' ', false, core::Json::error_handler_t::replace);
    calls.reportError(text);
}

// The handlers that plugins add to `haylen.platform.BridgeHandlers`, or to the registry that a plugin provides in its place, answer before the handlers of the platform, and a platform without native parts of plugins answers every other call as it is made.
void EnginePlatform::dispatchNative(std::uint64_t id, std::string_view method, std::string_view params, std::span<const std::vector<std::byte>> buffers, std::span<const varn::dataview::DataView> views) {
    const std::vector<HaylenBytes> callBuffers = ContractBuffers::toC(buffers);
    const std::vector<varn_dataview*> callViews = ContractBuffers::toC(views);
    const NativeCallsClient::Call call{.id = id, .method = method, .params = params, .buffers = callBuffers, .views = callViews};
    const BridgeHandlerClient handler = engine.findClient<BridgeHandlersClient>().find(method);
    if (handler.isPresent()) {
        handler.call(call);
        return;
    }

    if (!nativeCalls.isPresent()) {
        bridge->resolve(id, false, core::Json{{"message", BridgeRelay::describeUnanswered(method)}, {"code", "noHandler"}}.dump());
        return;
    }

    nativeCalls.dispatch(call);
}

void EnginePlatform::cancelNative(std::uint64_t id, std::string_view method) {
    const BridgeHandlerClient handler = engine.findClient<BridgeHandlersClient>().find(method);
    if (handler.isPresent()) {
        handler.cancel(id);
        return;
    }

    if (nativeCalls.isPresent()) {
        nativeCalls.cancel(id);
    }
}

// The services of the platform go once their replies can no longer reach the app.
void EnginePlatform::shutdown() {
    screens.reset();
    bridge.reset();
    accessibility.reset();
    system.reset();
    outputs.reset();
    displays.reset();
}

// A capture of the screen draws the frame that it reads also while native UI hides or covers the app, so whoever waits for it never waits for the person to close that UI. An app that nobody sees draws until its first complete frame, which tells that it loaded.
bool EnginePlatform::canDraw() const noexcept {
    if (state.unseen && state.frameRunner->isFrameComplete()) {
        return false;
    }

    const bool shown = !hiddenByScreen && !(covered && coveredFrameDrawn);
    return appState != core::Engine::AppState::Background && isTakingFrames() && (shown || state.composer->isReadingScreen()) && hasWindowArea();
}

bool EnginePlatform::hasWindowArea() const noexcept {
    const math::Vec2 framebuffer = state.window.getFramebufferSize();
    return !windowAttached || (framebuffer.x >= 1.0F && framebuffer.y >= 1.0F);
}

bool EnginePlatform::isTakingFrames() const noexcept {
    return state.window.isTakingFrames();
}

bool EnginePlatform::isWindowShown() const noexcept {
    return windowAttached && !windowSuspended;
}

bool EnginePlatform::isFrameTransparent() const noexcept {
    return state.window.isTransparent();
}

bool EnginePlatform::isHalted() const noexcept {
    using Halt = core::AppConfig::Lifecycle::Halt;
    if (covered) {
        return true;
    }

    switch (appState) {
    case core::Engine::AppState::Active:
        return false;
    case core::Engine::AppState::Inactive:
        return options.halt == Halt::Inactive;
    case core::Engine::AppState::Background:
        return options.halt != Halt::Never;
    }

    return false;
}

bool EnginePlatform::isHidden() const noexcept {
    return appState == core::Engine::AppState::Background;
}

// A car, a lock screen or a headset may start an app that never shows, whose sounds load there. The objects that a load makes on the GPU take their contents with the next frame that draws, so a system that runs no work on the GPU in the background never sees any. The system knows nothing of an embedded app, which waits until the app around it comes back.
bool EnginePlatform::isFinishingLoads() const noexcept {
    return !isHidden() || (backgroundAudio && !state.embedded);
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
    return state.launchReason;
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
}

// The platform runs the frames of an app in the background while it plays there, and the audio plugin keeps the output in step with the switch.
void EnginePlatform::setBackgroundAudio(bool value) {
    if (value && !backgroundAudioDeclared) {
        throw std::invalid_argument("The app plays in the background only when it declares that to the system, with the mode \"audio\" of \"UIBackgroundModes\" in its \"Info.plist\" on Apple platforms and a service of the type \"mediaPlayback\" in its manifest on Android, which a plugin that plays in the background brings.");
    }

    if (value == backgroundAudio) {
        return;
    }

    backgroundAudio = value;
    backgroundAudioService.setEnabled(value);
}

bool EnginePlatform::isBackgroundAudio() const noexcept {
    return backgroundAudio;
}

// Plugins and the viewport hear the simulated safe area at once, so the app reads it before the next frame.
void EnginePlatform::setSafeAreaSimulation(std::optional<SafeAreaSimulation> value) {
    safeAreaSimulation = std::move(value);
    safeArea.publish();
}

const std::optional<SafeAreaSimulation>& EnginePlatform::getSafeAreaSimulation() const noexcept {
    return safeAreaSimulation;
}

std::optional<Fold> EnginePlatform::getFold() const {
    const Window& window = state.window;
    if (foldSimulation) {
        return foldSimulation->getFold(window.getFramebufferSize(), window.getPixelDensity());
    }

    return window.getFold();
}

void EnginePlatform::setFoldSimulation(std::optional<FoldSimulation> value) {
    foldSimulation = std::move(value);
}

const std::optional<FoldSimulation>& EnginePlatform::getFoldSimulation() const noexcept {
    return foldSimulation;
}

std::span<const math::Rect2D> EnginePlatform::getCutouts() const noexcept {
    return cutouts;
}

const math::Insets& EnginePlatform::getReservedInsets() const noexcept {
    return reservedInsets;
}

void EnginePlatform::refreshReservedInsets() {
    reservedInsets = state.nativeOverlays.getReservedInsets();
}

// The square inside a round screen and the screen edges that native views reserve widen the safe area of the device, or the simulated one, edge by edge. An app without a window lays out at the size of its design, which nothing of the screen covers.
math::Insets EnginePlatform::getSafeAreaInsets() const {
    if (!windowAttached) {
        return {};
    }

    const Window& window = state.window;
    const math::Vec2 framebuffer = window.getFramebufferSize();
    math::Insets device = safeAreaSimulation ? safeAreaSimulation->getInsets(framebuffer, window.getPixelDensity()) : window.getSafeAreaInsets();
    if (isRound()) {
        device = widen(device, getRoundInsets(framebuffer));
    }

    return widen(device, reservedInsets);
}

Ambient EnginePlatform::getAmbient() const noexcept {
    return ambient;
}

bool EnginePlatform::isRound() const noexcept {
    return safeAreaSimulation ? safeAreaSimulation->isRound() : state.window.isRound();
}

// A round screen fills the circle that touches the shorter sides of the framebuffer, and the largest square inside that circle is the part that its curve leaves whole.
math::Insets EnginePlatform::getRoundInsets(math::Vec2 framebuffer) noexcept {
    const float side = std::min(framebuffer.x, framebuffer.y) / std::numbers::sqrt2_v<float>;
    const float horizontal = (framebuffer.x - side) * 0.5F;
    const float vertical = (framebuffer.y - side) * 0.5F;
    return {.left = horizontal, .top = vertical, .right = horizontal, .bottom = vertical};
}

math::Insets EnginePlatform::widen(const math::Insets& insets, const math::Insets& other) noexcept {
    return {.left = std::max(insets.left, other.left), .top = std::max(insets.top, other.top), .right = std::max(insets.right, other.right), .bottom = std::max(insets.bottom, other.bottom)};
}

SafeAreaService& EnginePlatform::getSafeArea() noexcept {
    return safeArea;
}

std::vector<NativePlugin> EnginePlatform::getNativePlugins() const {
    const std::vector<std::string> loaded = getNativeParts();
    std::vector<NativePlugin> all = NativePlugin::readAll(state.package, state.config.plugins);
    for (NativePlugin& plugin : all) {
        plugin.native = std::ranges::binary_search(loaded, plugin.id);
    }

    return all;
}

// A plugin of the app whose engine part joined the plugin set is native on every platform, besides the plugins whose native part the platform loaded.
std::vector<std::string> EnginePlatform::getNativeParts() const {
    std::vector<std::string> ids;
    for (const core::PluginScope::Member& member : state.plugins->getMembers()) {
        if (state.config.plugins.contains(std::string(member.getId()))) {
            ids.emplace_back(member.getId());
        }
    }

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

} // namespace haylen::platform
