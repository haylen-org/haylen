#include "runtime/sdl/Runtime.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <exception>
#include <format>
#include <memory>
#include <optional>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

// The runtime holds the entry points itself and enters the main callbacks of SDL through the functions they name.
#define SDL_MAIN_HANDLED
#include <SDL3/SDL_hints.h>
#include <SDL3/SDL_keyboard.h>
#include <SDL3/SDL_main.h>
#include <SDL3/SDL_timer.h>
#include <SDL3/SDL_touch.h>
#include <SDL3/SDL_video.h>

#include "haylen/core/AppError.hpp"
#include "haylen/core/ContractCallback.hpp"
#include "haylen/core/EmbeddingClient.hpp"
#include "haylen/core/ExceptionText.hpp"
#include "haylen/core/Log.hpp"
#include "haylen/platform/BoundaryGuard.hpp"
#include "haylen/platform/DesktopClient.hpp"
#include "haylen/platform/FrameDriverClient.hpp"
#include "haylen/platform/SystemDisplaysClient.hpp"
#include "platform/ContractDisplays.hpp"
#include "platform/LaunchOptions.hpp"
#include "platform/RuntimeServices.hpp"
#include "runtime/Player.hpp"
#include "runtime/Process.hpp"
#include "runtime/sdl/Hints.hpp"
#include "runtime/sdl/Layer.hpp"
#include "runtime/sdl/WindowService.hpp"

namespace haylen::platform::sdl {

Layer& Runtime::getLayer() {
    return platform::Process::getCurrent().getCapabilities().get<Layer>();
}

#if !defined(__APPLE__) || TARGET_OS_OSX
Runtime::Runtime(const Parts& parts) : window(parts.canvas), outputs({.follow = parts.followOutputWindow, .release = parts.releaseOutputWindow}), gamepads(parts.labelsGamepadsByVendor) {}
#else
Runtime::Runtime(const Parts& parts) : window(parts.canvas), outputs({.follow = parts.followOutputWindow, .release = parts.releaseOutputWindow}) {}
#endif

Runtime& Runtime::getRunning() {
    Runtime* running = getLayer().running;
    if (running == nullptr) {
        throw std::logic_error("The window of the app closed before its outputs. Open and close outputs while the window lives.");
    }

    return *running;
}

void Runtime::postToMain(std::function<void()> task) {
    Runtime* running = find();
    if (running == nullptr) {
        throw std::runtime_error("The window of the app is closed, so no main thread runs the work. Run it while the window is open.");
    }

    running->mainTasks.push_back(std::move(task));
}

NativeHandlesClient::Handles Runtime::getNativeHandles() {
    Runtime* running = find();
    if (running == nullptr) {
        return {.system = NativeHandlesClient::System::None, .frameOnMain = true};
    }

    return running->window.describeHandles();
}

Runtime* Runtime::find() noexcept {
    const Layer* layer = platform::Process::getCurrent().getCapabilities().find<Layer>();
    return layer != nullptr ? layer->running : nullptr;
}

int Runtime::run(int argc, char** argv) {
    if (!Player::loadPlugins(LaunchOptions::parse(argc, argv).plugins) || !Player::launchProcess(core::Kernel::Phase::Early)) {
        return Player::getExitStatus();
    }

    Layer& layer = getLayer();
    const Parts& parts = layer.parts;
    layer.commandCount = argc;
    layer.commandArguments = argv;
    if (parts.prepare) {
        parts.prepare();
    }

    const int status = SDL_RunApp(argc, argv, &Runtime::enter, nullptr);
    if (!parts.playsOnAfterReturn) {
        Player::shutdownProcess();
    }

    return status != 0 ? status : Player::getExitStatus();
}

void Runtime::post(const platform::Event& event) {
    posted.post(event);
}

void Runtime::scroll(math::Vec2 value, bool precise, input::KeyModifiers modifiers, std::uint64_t time) {
    Runtime* running = find();
    if (running == nullptr || !running->started) {
        return;
    }

    running->post({.type = platform::Event::Type::MouseScroll, .time = time, .modifiers = modifiers, .scroll = value, .preciseScroll = precise});
}

void Runtime::correctModifiers(input::KeyModifiers modifiers) noexcept {
    HeldModifiers::correct(modifiers);
}

// The pacer wakes the main callbacks for its frames, which wait for events between them, as the main thread of every native app does.
void Runtime::setPacer(std::unique_ptr<FramePacer> value) {
    pacer = std::move(value);
    SDL_SetHint(SDL_HINT_MAIN_CALLBACK_RATE, "waitevent");
    updateCallbackRate();
}

void Runtime::followScreen() {
    if (pacer != nullptr) {
        pacer->followScreen();
    }
}

void Runtime::filterBack() {
    SDL_SetEventFilter(&Runtime::onFilter, this);
}

#if !defined(__APPLE__) || TARGET_OS_OSX
void Runtime::pollGamepads(std::span<input::GamepadState> states) {
    if (Runtime* running = find()) {
        running->gamepads.poll(states);
    }
}

void Runtime::rumbleGamepad(std::size_t slot, const Rumble& rumble) {
    if (Runtime* running = find()) {
        running->gamepads.rumble(slot, rumble);
    }
}

void Runtime::setGamepadMotion(input::GamepadMotion::Sensors sensors) {
    if (Runtime* running = find()) {
        running->gamepads.setMotion(sensors);
    }
}
#endif

// The display of an output may have disconnected since the app asked for it, and the window system may refuse the window.
std::string Runtime::openOutput(std::uint32_t number, std::string_view display, const Output::Options& options) {
    const std::vector<Display> displays = ContractDisplays::read(RuntimeServices::require<SystemDisplaysClient>(Player::getKernel()));
    const auto found = std::ranges::find(displays, display, &Display::id);
    if (found == displays.end()) {
        return "The display \"" + std::string(display) + "\" disconnected before its output opened.";
    }

    Runtime& running = getRunning();
    try {
        running.outputs.open(number, *found, options, running.window);
    } catch (const std::runtime_error& error) {
        return error.what();
    }

    return {};
}

void Runtime::closeOutput(std::uint32_t number) {
    getRunning().outputs.close(number);
}

OutputReport Runtime::getOutputReport(std::uint32_t number) {
    return getRunning().outputs.getReport(number);
}

void Runtime::requestQuit() {
    SDL_Event event{};
    event.type = SDL_EVENT_QUIT;
    SDL_PushEvent(&event);
}

// An app that the debugger halts never goes on once the system ends the process, so nothing of it runs as it ends.
void Runtime::terminate() {
    if (Player::isHalted()) {
        return;
    }

    Player::handleEvent({.type = platform::Event::Type::QuitRequested});
    closing = true;
    quit();
}

// SDL keeps the events that it reads during a halt in its queue for the frames after it. The events that the platform needs at once, such as the moves to the background, and every frame that UIKit or a live resize asks for come back into the runtime during the pump, where the player holds the events and the frames do nothing.
bool Runtime::pumpHaltedEvents() {
    SDL_PumpEvents();
    return closing || SDL_HasEvent(SDL_EVENT_QUIT) || SDL_HasEvent(SDL_EVENT_WINDOW_CLOSE_REQUESTED) || SDL_HasEvent(SDL_EVENT_TERMINATING);
}

int Runtime::enterMainCallbacks() {
    const Layer& layer = getLayer();
    return enter(layer.commandCount, layer.commandArguments);
}

int Runtime::enter(int argc, char** argv) {
    return BoundaryGuard::run(__func__, EXIT_FAILURE, [&]() -> int { return SDL_EnterAppMainCallbacks(argc, argv, &Runtime::onInitialize, &Runtime::onIterate, &Runtime::onEvent, &Runtime::onQuit); });
}

// SDL hands the state to the quit callback also when the initialization fails, so the runtime exists before it initializes.
SDL_AppResult Runtime::onInitialize(void** state, int argc, char** argv) {
    // clang-format off
    return BoundaryGuard::run(__func__, SDL_APP_FAILURE, [&]() -> SDL_AppResult {
        auto* const runtime = std::make_unique<Runtime>(getLayer().parts).release();
        *state = runtime;
        return runtime->initialize(argc, argv);
    });
    // clang-format on
}

SDL_AppResult Runtime::onIterate(void* state) {
    // clang-format off
    return BoundaryGuard::run(__func__, SDL_APP_FAILURE, [&]() -> SDL_AppResult {
        if (Player::isHalted()) {
            return SDL_APP_CONTINUE;
        }

        return static_cast<Runtime*>(state)->iterate();
    });
    // clang-format on
}

// The filter runs as UIKit hands over the press, so a press of the back button that the system takes goes on to UIKit, which leaves the app.
bool Runtime::onFilter(void*, SDL_Event* event) {
    // clang-format off
    return BoundaryGuard::run(__func__, true, [&]() -> bool {
        if (!Events::isPlatformBack(*event)) {
            return true;
        }

        return Player::routeBack(event->type == SDL_EVENT_KEY_DOWN) == Player::Back::App;
    });
    // clang-format on
}

SDL_AppResult Runtime::onEvent(void* state, SDL_Event* event) {
    return BoundaryGuard::run(__func__, SDL_APP_FAILURE, [&]() -> SDL_AppResult { return static_cast<Runtime*>(state)->handle(*event); });
}

// The process ends right after, so an app that the debugger halts ends with it without going on.
void Runtime::onQuit(void* state, SDL_AppResult) {
    // clang-format off
    BoundaryGuard::run(__func__, [&] {
        if (Player::isHalted()) {
            return;
        }

        const std::unique_ptr<Runtime> runtime(static_cast<Runtime*>(state));
        runtime->quit();
    });
    // clang-format on
}

void Runtime::listenToPlayer() {
    if (getLayer().parts.hearPlayer) {
        Process::getCurrent().getEmbedding().listen(core::ContractCallback::make<core::EmbeddingClient::Report>(getLayer().parts.hearPlayer), {.owner = Process::getCurrent().getKernel().getOwner()});
    }
}

// Debug builds validate every call of the graphics API, and the app picks the GPU of a machine that has two.
SDL_AppResult Runtime::initialize(int argc, char** argv) {
    getLayer().running = this;
    try {
        Player::create(argc, argv, getLayer().parts.player);
        playerCreated = true;
        listenToPlayer();
    } catch (const std::exception& error) {
        return failStart(std::format("The player could not start: {}", core::ExceptionText::describe(error)));
    }

    if (Player::isLaunchForwarded()) {
        return SDL_APP_SUCCESS;
    }

    const core::AppConfig& config = Player::getOpeningConfig();
    window.setMaxPixelDensity(config.window.maxPixelDensity.value_or(0.0F));
    transparent = config.window.transparent;
    raisesForLinks = getLayer().parts.raiseWindow && config.window.raiseOnLink;
    Hints::apply(config, getLayer().parts.canvasSelector);
    for (const SDL_EventType drop : {SDL_EVENT_DROP_BEGIN, SDL_EVENT_DROP_FILE, SDL_EVENT_DROP_TEXT, SDL_EVENT_DROP_POSITION, SDL_EVENT_DROP_COMPLETE}) {
        SDL_SetEventEnabled(drop, getLayer().parts.readsDrops);
    }

    if (!SDL_Init(kSubsystems)) {
        return failStart("The window system of this machine could not start, so the app cannot open its window.");
    }

    if (!Player::launchProcess(core::Kernel::Phase::Platform)) {
        return SDL_APP_SUCCESS;
    }

    if (getLayer().parts.mapGamepads) {
        getLayer().parts.mapGamepads();
    }

    posted.start();
    heldModifiers.start();
    if (getLayer().parts.initialize) {
        getLayer().parts.initialize(*this);
    }

    // AppKit and UIKit lay out the views of the services over the window as soon as they create it, before the first frame initializes the app.
    platform::Process::getCurrent().setWindow(&window);
    return start();
}

// Without a player or a window there is no error screen, so a start that fails goes to the log and to the page, which would otherwise wait for an app that never starts.
SDL_AppResult Runtime::failStart(const std::string& reason) {
    core::Log::error("{}", reason);
    Player::reportFailure(core::AppError(reason).toJson());
    return SDL_APP_FAILURE;
}

// The app starts once its window opened, which may take some frames while a graphics API prepares, such as WebGPU, whose adapter the browser hands over in a later turn of its event loop.
SDL_AppResult Runtime::start() {
    try {
        if (!openWindow()) {
            return SDL_APP_CONTINUE;
        }
    } catch (const std::exception& error) {
        return failStart(core::ExceptionText::describe(error));
    }

    if (getLayer().parts.start) {
        getLayer().parts.start(*this);
    }

    Player::initialize();
    started = true;

    // The window opens for the link that launched the process.
    static_cast<void>(Process::getCurrent().getSystemState().getLinks().takeArrival());

    if (!isHiddenUntilComplete()) {
        window.show();
    }

    return closing ? SDL_APP_SUCCESS : SDL_APP_CONTINUE;
}

void Runtime::showWhenComplete() {
    if (isHiddenUntilComplete()) {
        window.show();
    }
}

// A desktop window, which no launch screen covers, stays hidden until the app drew its first complete frame, so it never shows empty. The windows of phones, televisions and pages show at once under the splash screen of their platform.
bool Runtime::isHiddenUntilComplete() noexcept {
    return RuntimeServices::find<DesktopClient>(Player::getKernel()).isPresent() && !(getLayer().parts.showsWindowAtOnce && getLayer().parts.showsWindowAtOnce());
}

SDL_DisplayID Runtime::findDisplay(const Display& display) {
    return getLayer().parts.findDisplay ? getLayer().parts.findDisplay(display) : Window::findDisplay(display);
}

// The graphics startup opens the window and starts the device of the first graphics API of the app that starts. The services of the platform place the window where `haylen.json` puts it on the desktop, since they know the desktop points of each monitor. A window without area, such as a canvas that its page hides, holds the start until it has one, so no device starts on a drawable without pixels.
bool Runtime::openWindow() {
    if (getLayer().parts.prepareWindow) {
        getLayer().parts.prepareWindow(Player::getOpeningConfig());
    }

    return Player::openGpuDevice();
}

// A window that opens again under a running app, whose graphics API started no more, takes the place of the one that the person saw. The pacer and the platform follow it as they followed the first one, and it shows at once.
void Runtime::openFor(gpu::Api api) {
    const core::AppConfig& config = Player::getOpeningConfig();
    const DesktopClient desktop = RuntimeServices::find<DesktopClient>(Player::getKernel());
    if (const Parts& parts = getLayer().parts; parts.readyWindow) {
        window.close();
        parts.readyWindow(api);
    }

    window.open(config.window, api);
    if (const std::optional<math::Rect2D> frame = Player::getOpeningFrame()) {
        desktop.setWindowFrame(*frame);
    }

    if (!started) {
        return;
    }

    if (pacer != nullptr) {
        pacer->followWindow(window.get());
    }

    if (desktop.isPresent()) {
        desktop.watchWindow();
    }

    if (desktop.isPresent() && !config.window.transparent) {
        desktop.setWindowBackground(config.splash.background);
    }

    window.show();
}

void Runtime::closeWindow() noexcept {
    if (pacer != nullptr) {
        pacer->followWindow(nullptr);
    }

    window.close();
}

// A Metal layer whose drawables the system never gives back offers no other ones to a new device either, so the platform puts a new one in its place.
void Runtime::renewContext() {
    if (window.getApi() == gpu::Api::Metal) {
        window.renewMetalLayer(getLayer().parts.renewMetalLayer);
        return;
    }

    window.renewGlContext();
    if (const GlContext* context = window.getGlContext()) {
        outputs.renewGlContexts(*context);
    }
}

// A runtime that closes never starts again, such as one that the system stopped at once from outside the frames, which AppKit does as it handles the quit of the Dock and of logging out.
SDL_AppResult Runtime::iterate() {
    if (offered != SDL_APP_CONTINUE) {
        return offered;
    }

    if (closing) {
        return SDL_APP_SUCCESS;
    }

    // The works for the main thread run in every iteration, also in one that plays no frame, and a work that asks for another runs it in the next iteration.
    runningMainTasks.swap(mainTasks);
    for (std::function<void()>& task : runningMainTasks) {
        BoundaryGuard::run("a work that a plugin runs on the main thread", [&] { task(); });
    }

    runningMainTasks.clear();

    // The events of the window wake the main callbacks too, and only a frame of the pacer plays.
    if (pacer != nullptr && !pacer->takeFrame()) {
        return SDL_APP_CONTINUE;
    }

    if (!started) {
        return start();
    }

    if (raisesForLinks && Process::getCurrent().getSystemState().getLinks().takeArrival() && window.canComeForward()) {
        getLayer().parts.raiseWindow();
    }

    const std::uint64_t now = takeFrameTime();
    const FrameDriverClient::Start start = Process::getCurrent().getFrameDriver().offer(static_cast<double>(now) / 1.0e9, timer.next(now, getDisplayRate()));
    if (!start.plays) {
        if (pacer != nullptr) {
            pacer->skipFrame();
        }

        return SDL_APP_CONTINUE;
    }

    // A frame draws only while the window system takes frames, so the swapchain never waits for a compositor that holds its callbacks.
    const bool presentable = pacer == nullptr || pacer->beginFrame();
    takingFrames = presentable;
    Player::frame(start.seconds);
    if (pacer != nullptr && presentable) {
        pacer->endFrame(Player::isDrawing());
    }

    followPresents();
    if (getLayer().parts.followFrame) {
        getLayer().parts.followFrame();
    }

    return closing ? SDL_APP_SUCCESS : SDL_APP_CONTINUE;
}

// The time of the display where the platform tells it, in nanoseconds of the clock of SDL, and the time that the frame starts everywhere else.
std::uint64_t Runtime::takeFrameTime() const {
    if (pacer != nullptr) {
        return pacer->getFrameTime();
    }

    const std::uint64_t now = SDL_GetTicksNS();
    const auto& takeFrameAge = getLayer().parts.takeFrameAge;
    return takeFrameAge ? now - std::min(now, takeFrameAge()) : now;
}

void Runtime::playBackgroundFrame() {
    if (!started || closing) {
        return;
    }

    Player::frame(timer.next(SDL_GetTicksNS(), 0.0));
}

// The next iteration of the main callbacks ends the runtime when this frame ended it.
void Runtime::playOfferedFrame() {
    if (offered == SDL_APP_CONTINUE) {
        offered = onIterate(this);
    }
}

bool Runtime::playFrame() {
    SDL_Event event{};
    while (SDL_PollEvent(&event)) {
        if (handle(event) != SDL_APP_CONTINUE) {
            return false;
        }
    }

    return iterate() == SDL_APP_CONTINUE;
}

// Controllers open as SDL connects them, also the ones connected before the app started, while the other events before the app started find no app to hear them.
SDL_AppResult Runtime::handle(const SDL_Event& event) {
    if (heldModifiers.take(event)) {
        return SDL_APP_CONTINUE;
    }

    if (pacer != nullptr && pacer->receiveWake(event)) {
        return SDL_APP_CONTINUE;
    }

#if !defined(__APPLE__) || TARGET_OS_OSX
    gamepads.handle(event);
#endif
    if (!started) {
        return SDL_APP_CONTINUE;
    }

    if (posted.isMarker(event)) {
        Player::handleEvent(posted.take());
        return closing ? SDL_APP_SUCCESS : SDL_APP_CONTINUE;
    }

    // The focus of every window of the app, also of the window of an output and of a window that closed, reaches the translation, which tells the app only when the keyboard comes into the windows of the app or leaves them all.
    if (event.type == SDL_EVENT_WINDOW_FOCUS_GAINED || event.type == SDL_EVENT_WINDOW_FOCUS_LOST) {
        if (event.window.windowID == SDL_GetWindowID(window.get())) {
            followWindow(event);
        }

        deliver(event);
        return closing ? SDL_APP_SUCCESS : SDL_APP_CONTINUE;
    }

    if (outputs.handle(event, heldModifiers.get())) {
        return SDL_APP_CONTINUE;
    }

    // The events that SDL still holds for a window that is gone belong to no window of the app.
    if (Events::isOfClosedWindow(event)) {
        return SDL_APP_CONTINUE;
    }

    // Files dropped on the window of an output reach nothing, since their point lies in no design of the app.
    if (event.type >= SDL_EVENT_DROP_FILE && event.type <= SDL_EVENT_DROP_POSITION) {
        if (event.drop.windowID == SDL_GetWindowID(window.get())) {
            if (std::optional<FileDropRelay::News> news = events.takeDrop(event.drop, getContext().density)) {
                Process::getCurrent().getSystemState().reportFiles(std::move(*news));
            }
        }

        return SDL_APP_CONTINUE;
    }

    followWindow(event);

    if (takes(event)) {
        deliver(event);
    }

    return closing ? SDL_APP_SUCCESS : SDL_APP_CONTINUE;
}

// A request to quit closes the window once the app heard it, as an app that quits itself does.
void Runtime::deliver(const SDL_Event& event) {
    translated.clear();
    events.translate(event, getContext(), translated);

    for (const platform::Event& translatedEvent : translated) {
        const bool focusChanged = translatedEvent.type == platform::Event::Type::FocusGained || translatedEvent.type == platform::Event::Type::FocusLost;
        if (focusChanged && getLayer().parts.followFocus) {
            getLayer().parts.followFocus(translatedEvent.type == platform::Event::Type::FocusGained);
        }

        Player::handleEvent(translatedEvent);

        if (translatedEvent.type == platform::Event::Type::QuitRequested) {
            closing = true;
        }
    }
}

// A runtime that ends before its app started, such as one whose window system or graphics API could not start or that handed its link to the instance that runs, cleans up the player it made too. The pacer stops first, while the device that may pace the window still lives.
void Runtime::quit() noexcept {
    if (pacer != nullptr) {
        pacer->stop();
    }

    started = false;
    if (std::exchange(playerCreated, false)) {
        Player::cleanup();
    }

    if (getLayer().parts.releaseWindow) {
        getLayer().parts.releaseWindow();
    }

    // A page plays on after the entry returned, so the process ends with the runtime that the page disposes of.
    if (getLayer().parts.playsOnAfterReturn) {
        Player::shutdownProcess();
    }

    pacer.reset();
    for (SDL_Cursor*& cursor : cursors) {
        if (cursor != nullptr) {
            SDL_DestroyCursor(std::exchange(cursor, nullptr));
        }
    }

    platform::Process::getCurrent().setWindow(nullptr);
    outputs.closeAll();
    window.close();
    getLayer().running = nullptr;
}

// The keys that reach the native field that edits a text field of the UI belong to that field, except the release of a key that the app heard go down before the field took the keyboard. Fingers count only on the screen itself, not on the trackpads that SDL also reports, and a pen hovers only over the window of the app.
bool Runtime::takes(const SDL_Event& event) const {
    switch (event.type) {
    case SDL_EVENT_MOUSE_WHEEL:
        return getLayer().parts.readsWheel;
    case SDL_EVENT_KEY_UP:
        return !isTextFieldFocused() || events.isHeld(event.key.scancode);
    case SDL_EVENT_KEY_DOWN:
        return !isTextFieldFocused();
    case SDL_EVENT_TEXT_INPUT:
        return getLayer().parts.readsText && !isTextFieldFocused();
    case SDL_EVENT_FINGER_DOWN:
    case SDL_EVENT_FINGER_MOTION:
    case SDL_EVENT_FINGER_UP:
    case SDL_EVENT_FINGER_CANCELED:
        return event.tfinger.touchID == SDL_PEN_TOUCHID || SDL_GetTouchDeviceType(event.tfinger.touchID) == SDL_TOUCH_DEVICE_DIRECT;
    case SDL_EVENT_PEN_PROXIMITY_IN:
    case SDL_EVENT_PEN_PROXIMITY_OUT:
    case SDL_EVENT_PEN_MOTION:
        return Events::getWindowId(event) == SDL_GetWindowID(window.get());
    default:
        return true;
    }
}

bool Runtime::isTextFieldFocused() {
    return getLayer().parts.isTextFieldFocused && getLayer().parts.isTextFieldFocused();
}

Events::Context Runtime::getContext() const noexcept {
    const bool appHoldsKeyboard = SDL_GetKeyboardFocus() == window.get() || outputs.holdsFocus();
    return {.density = window.getCoordinateScale(), .framebuffer = window.getPixelSize(), .modifiers = heldModifiers.get(), .appHoldsKeyboard = appHoldsKeyboard, .rawMotion = rawMotion};
}

// The window reads its size and scale again as they change, before the player resizes the swapchain to its drawable and the app hears it, the frames slow down while the window shows nothing, since no display paces them then, and the host follows the window into fullscreen and out of it. The Metal view of UIKit reports the size of its drawable on its own, such as when the scene turns to the orientation of the app after the window opened, before SDL reports the window resized.
void Runtime::followWindow(const SDL_Event& event) {
    switch (event.type) {
    case SDL_EVENT_WINDOW_PIXEL_SIZE_CHANGED:
    case SDL_EVENT_WINDOW_DISPLAY_SCALE_CHANGED:
    case SDL_EVENT_WINDOW_METAL_VIEW_RESIZED: {
        window.refresh();
        return;
    }
    case SDL_EVENT_WINDOW_MINIMIZED:
    case SDL_EVENT_WINDOW_RESTORED:
    case SDL_EVENT_WINDOW_HIDDEN:
    case SDL_EVENT_WINDOW_SHOWN:
    case SDL_EVENT_WINDOW_OCCLUDED:
    case SDL_EVENT_WINDOW_EXPOSED: {
        followVisibility();

        // A window that shows again may have lost its picture, such as one of X11 without a compositor, so an app that redraws on change draws it again.
        if (event.type == SDL_EVENT_WINDOW_EXPOSED) {
            Player::requestRedraw();
        }

        return;
    }
    case SDL_EVENT_WINDOW_ENTER_FULLSCREEN:
    case SDL_EVENT_WINDOW_LEAVE_FULLSCREEN:
        platform::Process::getCurrent().getCapabilities().get<WindowService>().followFullscreen(event.type == SDL_EVENT_WINDOW_ENTER_FULLSCREEN);
        return;
    case SDL_EVENT_WINDOW_DISPLAY_CHANGED:
        followScreen();
        return;
#if defined(_WIN32) || defined(__linux__)
    case SDL_EVENT_WINDOW_FOCUS_GAINED:
        textInput.restore();
        return;
#endif
    default:
        return;
    }
}

void Runtime::followVisibility() {
    const bool nowHidden = (SDL_GetWindowFlags(window.get()) & (SDL_WINDOW_MINIMIZED | SDL_WINDOW_HIDDEN | SDL_WINDOW_OCCLUDED)) != 0U;
    if (nowHidden != hidden) {
        hidden = nowHidden;
        updateCallbackRate();
    }
}

void Runtime::showCursor(platform::Window::Cursor value) {
    if (value == platform::Window::Cursor::Default) {
        SDL_SetCursor(SDL_GetDefaultCursor());
        return;
    }

    SDL_Cursor*& cursor = cursors[static_cast<std::size_t>(value)];
    if (cursor == nullptr) {
        cursor = SDL_CreateSystemCursor(toSystemCursor(value));
    }

    SDL_SetCursor(cursor);
}

SDL_SystemCursor Runtime::toSystemCursor(platform::Window::Cursor cursor) noexcept {
    using Cursor = platform::Window::Cursor;
    switch (cursor) {
    case Cursor::IBeam:
        return SDL_SYSTEM_CURSOR_TEXT;
    case Cursor::Crosshair:
        return SDL_SYSTEM_CURSOR_CROSSHAIR;
    case Cursor::PointingHand:
        return SDL_SYSTEM_CURSOR_POINTER;
    case Cursor::ResizeHorizontal:
        return SDL_SYSTEM_CURSOR_EW_RESIZE;
    case Cursor::ResizeVertical:
        return SDL_SYSTEM_CURSOR_NS_RESIZE;
    case Cursor::ResizeDiagonalDown:
        return SDL_SYSTEM_CURSOR_NWSE_RESIZE;
    case Cursor::ResizeDiagonalUp:
        return SDL_SYSTEM_CURSOR_NESW_RESIZE;
    case Cursor::ResizeAll:
        return SDL_SYSTEM_CURSOR_MOVE;
    case Cursor::NotAllowed:
        return SDL_SYSTEM_CURSOR_NOT_ALLOWED;
    default:
        return SDL_SYSTEM_CURSOR_DEFAULT;
    }
}

void Runtime::setFrameRate(int framesPerSecond) {
    frameRate = framesPerSecond;
    updateCallbackRate();
}

// The iterations follow the frame rate of the app, which SDL keeps by sleeping between them, and the present of each frame paces them without one. A pacer plays the frames at that rate instead, such as a display link at the rate of the layer of the window where the GPU device has it. A hidden window, which no display paces, runs them at most at `kHiddenRate`, and the frames that present nothing run at the refresh of the display of the window, so input still reaches the app at once. A page keeps the animation frames of the browser, which the frame rate thins out, since the timers that would replace them fire late.
void Runtime::updateCallbackRate() {
    const int target = frameRate;
    const int hiddenRate = target > 0 ? std::min(target, kHiddenRate) : kHiddenRate;
    if (pacer != nullptr) {
        pacer->pace(target, hiddenRate, hidden);
        return;
    }

    int rate = hidden ? hiddenRate : target;
    if (!hidden && getLayer().parts.followsAnimationFrames) {
        rate = 0;
    } else if (!hidden && !presenting && target == 0) {
        rate = getRefreshRate();
    }

    SDL_SetHint(SDL_HINT_MAIN_CALLBACK_RATE, std::to_string(rate).c_str());
}

// A frame that draws nothing presents nothing that the display could pace, so the rate of the iterations changes whenever the app starts or stops presenting.
void Runtime::followPresents() {
    const bool presented = Player::isDrawing();
    if (presented == presenting) {
        return;
    }

    presenting = presented;
    updateCallbackRate();
}

// A display that reports no refresh paces like a hidden window.
int Runtime::getRefreshRate() const {
    const double rate = getDisplayRate();
    return rate > 0.0 ? static_cast<int>(std::lround(rate)) : kHiddenRate;
}

double Runtime::getDisplayRate() const {
    const SDL_DisplayMode* mode = SDL_GetCurrentDisplayMode(SDL_GetDisplayForWindow(window.get()));
    if (mode == nullptr) {
        return 0.0;
    }

    // The fraction is exact, such as 60000 refreshes in 1001 seconds, which the rate rounds.
    if (mode->refresh_rate_numerator > 0 && mode->refresh_rate_denominator > 0) {
        return static_cast<double>(mode->refresh_rate_numerator) / static_cast<double>(mode->refresh_rate_denominator);
    }

    return static_cast<double>(mode->refresh_rate);
}

} // namespace haylen::platform::sdl
