#include "runtime/android/Runtime.hpp"

#include <android/input.h>
#include <dlfcn.h>
#include <jni.h>
#include <pthread.h>
#include <sched.h>
#include <sys/resource.h>

#include <algorithm>
#include <cerrno>
#include <cmath>
#include <ctime>
#include <exception>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <system_error>
#include <variant>
#include <vector>

#include "haylen/core/AppConfig.hpp"
#include "haylen/core/EngineHolds.hpp"
#include "haylen/core/ExceptionText.hpp"
#include "haylen/core/Kernel.hpp"
#include "haylen/core/LifetimeSource.hpp"
#include "haylen/core/Log.hpp"
#include "haylen/gpu/Devices.hpp"
#include "haylen/platform/BoundaryGuard.hpp"
#include "haylen/platform/Display.hpp"
#include "haylen/platform/Displays.hpp"
#include "haylen/platform/FrameDriverClient.hpp"
#include "runtime/Player.hpp"
#include "runtime/Process.hpp"
#include "runtime/android/Activity.hpp"
#include "runtime/android/Bridge.hpp"
#include "runtime/android/Displays.hpp"
#include "runtime/android/FrameTransactions.hpp"
#include "runtime/android/Gamepads.hpp"
#include "runtime/android/InputEvents.hpp"
#include "runtime/android/MouseWheel.hpp"
#include "runtime/android/Outputs.hpp"
#include "runtime/android/Plugins.hpp"
#include "runtime/android/RotaryInput.hpp"
#include "runtime/android/Services.hpp"
#include "runtime/android/TextInput.hpp"

namespace haylen::platform::android {

Runtime::Runtime(Parts value) : window(value.activity), graphics(window, *value.transactions), parts(std::move(value)) {}

// The plugins of the process start as the library loads, and a process that ends before its first app closes the activity where that app would start. From then on every hold of the engine starts the app when no app runs.
jint Runtime::load(JavaVM& vm) {
    // clang-format off
    const std::optional<std::string_view> missing = Process::start({
        .name = "android",
        .provide = [&vm](RuntimePlugin& runtime) { Services::provide(runtime, vm); },
        .openBundledPackage = &Services::openBundledPackage,
        .openNotices = &Services::openNotices});
    // clang-format on
    if (missing) {
        core::Log::error("{}", *missing);
        return JNI_ERR;
    }

    Process::getCurrent().getCapabilities().get<Bridge>().attach();
    Player::launchProcess(core::Kernel::Phase::Early);
    Player::getKernel().getEngineHolds().setWake(&Runtime::wake);
    return JNI_VERSION_1_6;
}

// The platform phase of the process runs once the first activity exists. The callbacks that the runtime leaves out belong to the Java side of `HaylenActivity`, which reports the insets, the density, the orientation, the theme and the warnings of low memory itself, and keeps the state that outlives the process.
void Runtime::attach(GameActivity& gameActivity) {
    Player::launchProcess(core::Kernel::Phase::Platform);
    GameActivityCallbacks& callbacks = *gameActivity.callbacks;
    callbacks.onResume = &onResume;
    callbacks.onPause = &onPause;
    callbacks.onDestroy = &onDestroy;
    callbacks.onWindowFocusChanged = &onWindowFocusChanged;
    callbacks.onNativeWindowCreated = &onNativeWindowCreated;
    callbacks.onNativeWindowResized = &onNativeWindowResized;
    callbacks.onNativeWindowDestroyed = &onNativeWindowDestroyed;
    callbacks.onTouchEvent = &onTouchEvent;
    callbacks.onKeyDown = &onKey;
    callbacks.onKeyUp = &onKey;
    Runtime& runtime = Process::getCurrent().getCapabilities().get<Runtime>();
    gameActivity.instance = &runtime;
    runtime.start(&gameActivity);
}

// The plugin that holds the engine before any activity started the process, such as a service that a car binds to, starts the platform phase of the process itself.
jlong Runtime::hold(std::string reason) {
    Player::launchProcess(core::Kernel::Phase::Platform);
    auto owner = std::make_unique<core::LifetimeSource>();
    Player::getKernel().getEngineHolds().hold(std::move(reason), owner->getLifetime());
    return reinterpret_cast<jlong>(owner.release());
}

// The frame thread notices the end of the hold in its next frame or tick, which the message brings forward.
void Runtime::release(jlong handle) noexcept {
    std::unique_ptr<core::LifetimeSource>(reinterpret_cast<core::LifetimeSource*>(handle)).reset();
    Process::getCurrent().getCapabilities().get<Runtime>().messages.push(MessageQueue::Signal::Held);
}

void Runtime::wake() {
    Process::getCurrent().getCapabilities().get<Runtime>().start(nullptr);
}

std::uint64_t Runtime::runOnFrameThread(std::function<void()> task) {
    const std::scoped_lock lock(threadMutex);
    if (running) {
        return messages.push(MessageQueue::Task{.run = std::move(task)});
    }

    task();
    return 0;
}

// Only a frame thread that runs plays an app, so an event that comes while it stopped goes nowhere, as every event without an app does.
void Runtime::postWindowEvent(Event event) {
    const std::scoped_lock lock(threadMutex);
    if (!running) {
        return;
    }

    // clang-format off
    messages.push(MessageQueue::Task{.run = [event]() mutable {
        const float scale = NativeWindow::getScale();
        event.position = event.position * scale;
        event.delta = event.delta * scale;
        event.keyboardFrame = {event.keyboardFrame.x * scale, event.keyboardFrame.y * scale, event.keyboardFrame.width * scale, event.keyboardFrame.height * scale};
        Player::handleEvent(event);
    }});
    // clang-format on
}

// A frame thread that runs takes the new activity or the news of the hold, and one that stopped is joined and started again, which waits for the end of the app that it was stopping.
void Runtime::start(GameActivity* first) {
    const std::scoped_lock lock(threadMutex);
    if (running) {
        if (first != nullptr) {
            attaching = true;
            messages.push(MessageQueue::Attached{.activity = first});
        } else {
            messages.push(MessageQueue::Signal::Held);
        }

        return;
    }

    if (thread.joinable()) {
        thread.join();
    }

    starting = first;
    stopping = false;
    frameRequested = false;
    running = true;
    thread = std::thread(&Runtime::run, this);
}

void Runtime::onResume(GameActivity* gameActivity) {
    BoundaryGuard::run(__func__, [&] { from(gameActivity).messages.push(MessageQueue::Signal::Resumed); });
}

void Runtime::onPause(GameActivity* gameActivity) {
    BoundaryGuard::run(__func__, [&] { from(gameActivity).messages.push(MessageQueue::Signal::Paused); });
}

// GameActivity frees itself once this returns, so the frame thread lets go of the activity first, and ends the app and itself when no hold keeps the engine.
void Runtime::onDestroy(GameActivity* gameActivity) {
    // clang-format off
    BoundaryGuard::run(__func__, [&] {
        Runtime& runtime = from(gameActivity);
        gameActivity->instance = nullptr;
        const bool relaunching = runtime.parts.activity->isRelaunching(gameActivity->javaGameActivity);
        runtime.finishWith(MessageQueue::Detached{.activity = gameActivity, .relaunching = relaunching});
    });
    // clang-format on
}

// A frame thread that stops handles what came before it stopped and then lets go of everything, so its end answers for a message that it takes no more.
void Runtime::finishWith(const MessageQueue::Payload& payload) {
    std::optional<std::uint64_t> sequence;
    {
        const std::scoped_lock lock(threadMutex);
        if (running) {
            sequence = messages.push(payload);
        }
    }

    if (sequence) {
        messages.waitHandled(*sequence);
    }

    const std::scoped_lock lock(threadMutex);
    if (!running && thread.joinable()) {
        thread.join();
    }
}

// The focus of the window changes while a dialog or the notification shade covers the app, in order with the input, so the axes of controllers that it releases never come back from an event before it.
void Runtime::onWindowFocusChanged(GameActivity* gameActivity, bool focused) {
    BoundaryGuard::run(__func__, [&] { from(gameActivity).messages.push(focused ? MessageQueue::Signal::FocusGained : MessageQueue::Signal::FocusLost); });
}

// A new window has the size of its view until the runtime sizes its buffers.
void Runtime::onNativeWindowCreated(GameActivity* gameActivity, ANativeWindow* nativeWindow) {
    BoundaryGuard::run(__func__, [&] { from(gameActivity).messages.push(MessageQueue::Window{.window = nativeWindow, .width = ANativeWindow_getWidth(nativeWindow), .height = ANativeWindow_getHeight(nativeWindow)}); });
}

void Runtime::onNativeWindowResized(GameActivity* gameActivity, ANativeWindow* nativeWindow, std::int32_t width, std::int32_t height) {
    BoundaryGuard::run(__func__, [&] { from(gameActivity).messages.push(MessageQueue::Window{.window = nativeWindow, .width = width, .height = height}); });
}

// Android destroys the window once this returns, so the frame thread lets go of it first.
void Runtime::onNativeWindowDestroyed(GameActivity* gameActivity, ANativeWindow* nativeWindow) {
    BoundaryGuard::run(__func__, [&] { from(gameActivity).finishWith(MessageQueue::WindowDestroyed{.window = nativeWindow}); });
}

bool Runtime::onTouchEvent(GameActivity* gameActivity, const GameActivityMotionEvent* event) {
    // clang-format off
    return BoundaryGuard::run(__func__, false, [&]() -> bool {
        from(gameActivity).messages.push(InputEvents::copyMotion(*event));
        return true;
    });
    // clang-format on
}

// The UI thread answers at once whether the app takes a key, and a key that the app leaves goes on to the views and the system, such as back, which reaches the app through the back callback of the activity.
bool Runtime::onKey(GameActivity* gameActivity, const GameActivityKeyEvent* event) {
    // clang-format off
    return BoundaryGuard::run(__func__, false, [&]() -> bool {
        KeyClaims::Action action = KeyClaims::Action::Release;
        if (event->action == AKEY_EVENT_ACTION_DOWN) {
            action = event->repeatCount == 0 ? KeyClaims::Action::Press : KeyClaims::Action::Repeat;
        } else if (event->action != AKEY_EVENT_ACTION_UP) {
            return false;
        }

        Runtime& runtime = from(gameActivity);
        if (!runtime.keys.take(event->keyCode, action, InputEvents::wantsKey(*event, *runtime.parts.gamepads))) {
            return false;
        }

        runtime.messages.push(*event);
        return true;
    });
    // clang-format on
}

int Runtime::onMessages(int, int, void* data) {
    // clang-format off
    return BoundaryGuard::run(__func__, 1, [&]() -> int {
        static_cast<Runtime*>(data)->handleMessages();
        return 1;
    });
    // clang-format on
}

// The Choreographer stamps the frame with the monotonic clock, which the ticks of a paused app read too. The looper may call the frame before the queue when both are ready, so the frame takes the input that already waits first, and a message among it may stop the app or take its window.
void Runtime::onFrameCallback(std::int64_t frameNanoseconds, void* data) {
    // clang-format off
    BoundaryGuard::run(__func__, [&] {
        Runtime& runtime = *static_cast<Runtime*>(data);
        runtime.frameRequested = false;
        runtime.handleMessages();
        if (runtime.stopping || !runtime.pacer.isDrawing()) {
            return;
        }

        runtime.requestFrame();
        const double now = static_cast<double>(frameNanoseconds) / 1.0e9;
        runtime.offerFrame(now, InputEvents::toEngineTime(frameNanoseconds));
    });
    // clang-format on
}

// The window is installed before the player opens the app, and an app that a hold starts hears that it has no window before it starts. Devices before Android 10 lack `AChoreographer_postFrameCallback64` and draw a frame per turn of the loop instead, which the swap of each frame paces.
void Runtime::run() {
    pthread_setname_np(pthread_self(), "haylen-frame");
    raisePriority();
    looper = ALooper_prepare(0);
    ALooper_addFd(looper, messages.getDescriptor(), ALOOPER_POLL_CALLBACK, ALOOPER_EVENT_INPUT, &onMessages, this);
    postFrameCallback = reinterpret_cast<PostFrameCallback>(dlsym(RTLD_DEFAULT, "AChoreographer_postFrameCallback64"));
    if (postFrameCallback != nullptr) {
        choreographer = AChoreographer_getInstance();
    }

    setWindowFrameRate = reinterpret_cast<SetWindowFrameRate>(dlsym(RTLD_DEFAULT, "ANativeWindow_setFrameRate"));

    Process::getCurrent().setWindow(&window);
    window.setRunning(true);
    openApp();
    if (starting != nullptr) {
        activity = starting;
    } else {
        Player::handleEvent({.type = Event::Type::WindowDetached});
        startApp();
    }

    loop();

    // The messages that came before the thread stopped still run, so no thread that waits for one of them waits for ever.
    end();
    activity = nullptr;
    handleMessages();
    letGoOfWindow();
    graphics.release();
    window.setRunning(false);
    Process::getCurrent().setWindow(nullptr);
    ALooper_removeFd(looper, messages.getDescriptor());
}

// A thread starts with the priority of the thread that started it, so without this the frames would run at whatever the thread that brought the first activity or hold had, and the workers of the engine, which the frame thread starts, would compete with the frames at the same priority. The kernel gives them the usual one instead.
void Runtime::raisePriority() {
    const sched_param usual{};
    if (sched_setscheduler(0, SCHED_OTHER | SCHED_RESET_ON_FORK, &usual) != 0 || setpriority(PRIO_PROCESS, 0, kFramePriority) != 0) {
        core::Log::warning("Android refused the priority of the frame thread, so other threads may hold its frames up: {}.", std::generic_category().message(errno));
    }
}

// Reads the package and the settings of the app that starts next.
void Runtime::openApp() {
    started = false;
    ended = false;
    quitRequested = false;
    quitOrdered = false;

    // Android starts apps without a command line, so a debuggable app takes the development server from the intent that launched it, and every app takes its graphics API and its launch arguments from that intent.
    std::vector<std::string> arguments{"haylen"};
    if (std::string server = parts.activity->getDevelopmentServer(); !server.empty()) {
        arguments.emplace_back("--dev-server");
        arguments.push_back(std::move(server));
    }

    if (std::string graphicsApi = parts.activity->getGraphicsApi(); !graphicsApi.empty()) {
        arguments.emplace_back("--graphics-api");
        arguments.push_back(std::move(graphicsApi));
    }

    const std::vector<std::string> launchArguments = parts.activity->getLaunchArguments();
    if (!launchArguments.empty()) {
        arguments.emplace_back("--");
        arguments.insert(arguments.end(), launchArguments.begin(), launchArguments.end());
    }

    std::vector<char*> argv;
    for (std::string& argument : arguments) {
        argv.push_back(argument.data());
    }

    // The activity keeps whether the app before it took back, so back goes to the app that starts until its first frame played.
    backReported = true;
    parts.activity->captureBack(true);

    // Every activity of the process starts the runtime anew, and the first one may have ended before, so each one holds its splash screen and reads the axes of its devices.
    parts.activity->holdSplashScreen();
    Gamepads::enableAxes();
    MouseWheel::enableAxes();
    RotaryInput::enableAxes();
    InputEvents::enableAxes();

    // The audio library of the engine plays through the audio device of Android, the activity closes after a failure that no app recovers from, and the debugger may halt the frame thread, which runs apart from the UI thread of the activity.
    Player::create(static_cast<int>(argv.size()), argv.data(), {.audioDevice = true, .keepsWindowAfterFailure = false, .overlaysEveryPackage = false, .canHaltFrames = true});
    const core::AppConfig::Window& config = Player::getOpeningConfig().window;
    window.setMaxPixelDensity(config.maxPixelDensity.value_or(0.0F));
    graphics.configure({.sampleCount = config.sampleCount, .vsync = config.vsync});
    pacesFrames = config.framePacing;
}

// A display of a plugin that shows the app draws its frames at the refresh of the display, also without an activity.
void Runtime::loop() {
    while (!isDone()) {
        pacer.setDisplayShown(Process::getCurrent().getProvidedDisplays().hasForeground());
        if (choreographer != nullptr) {
            requestFrame();
            ALooper_pollOnce(tick(), nullptr, nullptr, nullptr);
            continue;
        }

        // A frame that presented nothing, such as one of an app that redraws on change while nothing changed, left no swap to pace the next one, so the refresh of the display paces it.
        const double now = getTime();
        const bool refreshPaces = frameRate == 0 && !Player::isDrawing();
        if (pacer.isDrawing() && (!refreshPaces || refreshRate.takeFrame(now))) {
            offerFrame(now);
        }

        const double wait = refreshPaces ? refreshRate.getWaitSeconds(getTime()) : Process::getCurrent().getFrameDriver().getWaitSeconds(getTime());
        ALooper_pollOnce(pacer.isDrawing() ? static_cast<int>(std::ceil(wait * 1000.0)) : tick(), nullptr, nullptr, nullptr);
    }
}

// The frame thread stops once the app ended or no activity and no hold keep it, which the lock decides together with a new hold, so a hold that comes as the thread stops starts it again.
bool Runtime::isDone() {
    if (stopping || activity != nullptr) {
        return stopping;
    }

    const std::scoped_lock lock(threadMutex);
    if (attaching || (!ended && Player::getKernel().getEngineHolds().isHeld())) {
        return false;
    }

    running = false;
    stopping = true;
    return true;
}

void Runtime::handleMessages() {
    messages.quiet();
    MessageQueue::Message message;
    while (messages.pop(message)) {
        if (const auto* signal = std::get_if<MessageQueue::Signal>(&message.payload)) {
            handle(*signal);
        } else if (const auto* change = std::get_if<MessageQueue::Window>(&message.payload)) {
            openWindow(*change);
        } else if (const auto* destroyed = std::get_if<MessageQueue::WindowDestroyed>(&message.payload)) {
            closeWindow(*destroyed);
        } else if (const auto* attached = std::get_if<MessageQueue::Attached>(&message.payload)) {
            attachActivity(*attached->activity);
        } else if (const auto* detached = std::get_if<MessageQueue::Detached>(&message.payload)) {
            detachActivity(*detached);
        } else if (const auto* task = std::get_if<MessageQueue::Task>(&message.payload)) {
            task->run();
        } else if (const auto* motion = std::get_if<MessageQueue::Motion>(&message.payload)) {
            InputEvents::dispatchMotion(*motion, *parts.gamepads);
        } else if (const auto* key = std::get_if<GameActivityKeyEvent>(&message.payload)) {
            InputEvents::dispatchKey(*key, *parts.gamepads);
        }
    }

    messages.markHandled();
}

// The app hears every change of the lifecycle, also before it starts, so it starts in the state that the activity is in.
void Runtime::handle(MessageQueue::Signal signal) {
    switch (signal) {
    case MessageQueue::Signal::Resumed:
        pacer.setResumed(true);
        Player::handleEvent({.type = Event::Type::Resumed});
        break;
    case MessageQueue::Signal::Paused:
        pacer.setResumed(false);
        Player::handleEvent({.type = Event::Type::Suspended});
        break;
    case MessageQueue::Signal::FocusGained:
        Player::handleEvent({.type = Event::Type::FocusGained});
        break;
    case MessageQueue::Signal::FocusLost:
        // Android sends the axes of controllers only to the window with the focus, so a stick released while another window has it would keep its last value.
        parts.gamepads->releaseAxes();
        Player::handleEvent({.type = Event::Type::FocusLost});
        break;
    case MessageQueue::Signal::Held:
        break;
    }
}

// An activity that comes while the app runs without one gives it its window again, and one that comes after the app quit, while its own activity still ends, starts the app anew.
void Runtime::attachActivity(GameActivity& attached) {
    {
        const std::scoped_lock lock(threadMutex);
        attaching = false;
    }

    activity = &attached;
    if (ended) {
        openApp();
        return;
    }

    Player::handleEvent({.type = Event::Type::WindowAttached});
}

// An activity that goes while a hold lasts or whose successor comes leaves the app running without a window. The successor of an activity that relaunches comes at once, so the app waits for it with its state. Otherwise the app ends here, while the Java side of the activity that it may still call is there, and the frame thread stops. An older activity that goes after a newer one attached changes nothing.
void Runtime::detachActivity(const MessageQueue::Detached& detached) {
    if (activity != detached.activity) {
        return;
    }

    activity = nullptr;
    {
        const std::scoped_lock lock(threadMutex);
        if (detached.relaunching && !ended) {
            attaching = true;
        }

        if (!attaching && (ended || !Player::getKernel().getEngineHolds().isHeld())) {
            running = false;
            stopping = true;
        }
    }

    if (stopping) {
        end();
        return;
    }

    // The app may hold the engine or hand the frame thread work as it hears this, which takes the lock.
    Player::handleEvent({.type = Event::Type::WindowDetached});
}

// A window that the app cannot draw into ends the app, which explains why in the log.
void Runtime::openWindow(const MessageQueue::Window& message) {
    const bool resized = window.getNative() == message.window;
    window.open(*message.window, message.width, message.height);
    pacer.setWindow(true);

    if (!resized) {
        voteFrameRate();
        refreshRate.setTarget(static_cast<int>(std::lround(getHighestRefreshRate())));
        graphics.setPacing(describePacing());
        try {
            graphics.attachWindow(Player::getGpuDevice());
        } catch (const std::exception& error) {
            core::Log::error("The app cannot draw into the window of the activity. {}", core::ExceptionText::describe(error));
            quit();
            finishFrame();
            return;
        }
    }

    // The player resizes the swapchain to the window before the app hears it.
    Player::handleEvent({.type = Event::Type::Resized});
}

// The window of an older activity that goes after a newer one opened its own changes nothing.
void Runtime::closeWindow(const MessageQueue::WindowDestroyed& message) {
    if (window.getNative() != message.window) {
        return;
    }

    letGoOfWindow();
}

// The window may belong to an activity that outlives the frame thread, which stops when a newer activity goes before it brought its own window, and nothing tells a stopped thread that the older window goes. So a thread that stops lets go of its window too, and the next one starts without any.
void Runtime::letGoOfWindow() {
    graphics.detachWindow(Player::getGpuDevice());
    graphics.setPacing({});
    window.close();
    pacer.setWindow(false);
}

void Runtime::requestFrame() {
    if (frameRequested || ended || !pacer.isDrawing()) {
        return;
    }

    postFrameCallback(choreographer, &onFrameCallback, this);
    frameRequested = true;
}

void Runtime::setMaxPixelDensity(float cap) {
    window.setMaxPixelDensity(cap);
    window.refresh();
}

void Runtime::setVsync(bool value) noexcept {
    graphics.setVsync(value);
}

void Runtime::setFrameRate(int framesPerSecond) {
    frameRate = framesPerSecond;
    voteFrameRate();
}

// Android picks the refresh of the display among the modes of its resolution from the votes of the windows, and a window without a vote may stay at 60 hertz on a display that refreshes faster, so a window without a frame rate votes for the highest refresh of its display.
void Runtime::voteFrameRate() {
    ANativeWindow* nativeWindow = window.getNative();
    if (setWindowFrameRate == nullptr || nativeWindow == nullptr) {
        return;
    }

    float rate = static_cast<float>(frameRate);
    if (rate == 0.0F) {
        rate = getHighestRefreshRate();
    }

    if (setWindowFrameRate(nativeWindow, rate, ANATIVEWINDOW_FRAME_RATE_COMPATIBILITY_DEFAULT) != 0) {
        core::Log::warning("Android refused the frame rate {} of the window.", rate);
    }
}

// A display whose refresh Android does not tell shows each frame as soon as it is ready.
gpu::Surface::Pacing Runtime::describePacing() const {
    const float rate = getHighestRefreshRate();
    if (!pacesFrames || activity == nullptr || rate <= 0.0F) {
        return {};
    }

    return {.vm = activity->vm, .activity = activity->javaGameActivity, .refreshNanoseconds = static_cast<std::uint64_t>(std::llround(1.0e9 / static_cast<double>(rate)))};
}

// The highest refresh among the modes of the display of the window, or 0 when the window lies on no display that Android lists.
float Runtime::getHighestRefreshRate() const {
    float rate = 0.0F;
    const std::string id = parts.displays->getWindowDisplayId();
    for (const Display& display : parts.displays->getDisplays()) {
        if (display.id != id) {
            continue;
        }

        rate = display.refreshRate;
        for (const Display::Mode& mode : display.modes) {
            rate = std::max(rate, mode.refreshRate);
        }
    }

    return rate;
}

void Runtime::startApp() {
    started = true;
    pacer.setStarted(true);
    Player::initialize();
}

// Counts the seconds since the last offer or tick at a time of the monotonic clock. The Choreographer tells when the display refreshes, which is more exact than the rate that the display says, so the timer finds the pace in the times alone.
double Runtime::takeElapsed(double now) noexcept {
    return timer.next(static_cast<std::uint64_t>(now * 1.0e9), 0.0);
}

// The offers that play no frame keep their time in the driver for the frame that plays next.
void Runtime::offerFrame(double now, std::uint64_t refreshTime) {
    const FrameDriverClient::Start start = Process::getCurrent().getFrameDriver().offer(now, takeElapsed(now));
    if (start.plays) {
        drawFrame(start.seconds, refreshTime);
    }
}

// The app of an activity starts with the first frame, when the activity first shows its window.
void Runtime::drawFrame(double seconds, std::uint64_t refreshTime) {
    if (ended) {
        return;
    }

    if (!started) {
        startApp();
    }

    parts.outputs->beginFrame();
    Player::frame(seconds, refreshTime);
    parts.outputs->endFrame();
    finishFrame();
}

// The app draws its ambient look, or its usual one again, in a frame of its own, and only the updates of the system play frames while the mode lasts.
void Runtime::changeAmbient(const Ambient& value) {
    parts.activity->setAmbient(value);
    // clang-format off
    runOnFrameThread([this, active = value.active] {
        pacer.setAmbient(active);
        if (pacer.isAmbientShown()) {
            drawFrame(takeElapsed(getTime()));
        }
    });
    // clang-format on
}

void Runtime::updateAmbient() {
    // clang-format off
    runOnFrameThread([this] {
        if (pacer.isAmbientShown()) {
            drawFrame(takeElapsed(getTime()));
        }
    });
    // clang-format on
}

// Runs the tick of a paused app once it is due, whose suspended app draws nothing, and returns how long the loop may wait for messages.
int Runtime::tick() {
    const double now = getTime();
    if (pacer.takeTick(now)) {
        parts.outputs->beginFrame();
        Player::frame(takeElapsed(now));
        parts.outputs->endFrame();
        finishFrame();
    }

    return pacer.getWaitMilliseconds(getTime());
}

// A quit ends the app and finishes the activity, whose destruction then ends the frame thread, which stops at once without an activity. The process lives on, since an exit would run the destructors of static objects while the threads of Android still use them.
void Runtime::finishFrame() {
    reportBack();
    if (quitRequested) {
        quitRequested = false;
        quitOrdered = true;
        Player::handleEvent({.type = Event::Type::QuitRequested});
    }

    if (!quitOrdered || ended) {
        return;
    }

    end();
    if (activity != nullptr) {
        GameActivity_finish(activity);
    }
}

// Back reaches the app only through the back callback of the activity, which is enabled only while the app takes back, plays as a launched app, still starts or edits a text field, so the predictive back animation of the system plays only when back leaves the app.
void Runtime::reportBack() {
    const bool captured = !Player::isBackToSystem() || parts.textInput->isEditing();
    if (captured == backReported) {
        return;
    }

    backReported = captured;
    parts.activity->captureBack(captured);
}

void Runtime::end() {
    if (ended) {
        return;
    }

    ended = true;
    pacer.setStarted(false);
    Player::cleanup();
    parts.plugins->stop();
}

double Runtime::getTime() noexcept {
    timespec now{};
    clock_gettime(CLOCK_MONOTONIC, &now);
    return static_cast<double>(now.tv_sec) + static_cast<double>(now.tv_nsec) / 1.0e9;
}

} // namespace haylen::platform::android

extern "C" {

// GameActivity starts the native side of each activity here, and the Java side keeps the state that outlives the process, so the native side ignores the saved state.
JNIEXPORT void GameActivity_onCreate(GameActivity* activity, void*, size_t) {
    haylen::platform::BoundaryGuard::run(__func__, [&] { haylen::platform::android::Runtime::attach(*activity); });
}
}
