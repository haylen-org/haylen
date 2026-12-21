#include "platform/android/AndroidRuntime.hpp"

#include <android/input.h>
#include <dlfcn.h>
#include <jni.h>
#include <pthread.h>

#include <algorithm>
#include <cmath>
#include <ctime>
#include <exception>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <variant>
#include <vector>

#include "haylen/core/AppConfig.hpp"
#include "haylen/core/EngineHolds.hpp"
#include "haylen/core/Kernel.hpp"
#include "haylen/core/LifetimeSource.hpp"
#include "haylen/core/Log.hpp"
#include "haylen/gpu/Devices.hpp"
#include "haylen/platform/Display.hpp"
#include "haylen/platform/Displays.hpp"
#include "platform/BoundaryGuard.hpp"
#include "platform/Player.hpp"
#include "platform/Process.hpp"
#include "platform/android/AndroidActivity.hpp"
#include "platform/android/AndroidBridge.hpp"
#include "platform/android/AndroidDisplays.hpp"
#include "platform/android/AndroidGamepads.hpp"
#include "platform/android/AndroidInputEvents.hpp"
#include "platform/android/AndroidMouseWheel.hpp"
#include "platform/android/AndroidOutputs.hpp"
#include "platform/android/AndroidServices.hpp"
#include "platform/android/AndroidTextInput.hpp"

namespace haylen::platform {

AndroidRuntime::AndroidRuntime(Parts value) : window(value.activity), graphics(window), parts(std::move(value)) {}

// The plugins of the process start as the library loads, and a process that ends before its first app closes the activity where that app would start. From then on every hold of the engine starts the app when no app runs.
jint AndroidRuntime::load(JavaVM& vm) {
    // clang-format off
    const std::optional<std::string_view> missing = Process::start({
        .name = "android",
        .provide = [&vm](RuntimePlugin& runtime) { AndroidServices::provide(runtime, vm); },
        .openBundledPackage = &AndroidServices::openBundledPackage});
    // clang-format on
    if (missing) {
        core::Log::error("{}", *missing);
        return JNI_ERR;
    }

    Process::getCurrent().getCapabilities().get<AndroidBridge>().attach();
    Player::launchProcess(core::Kernel::Phase::Early);
    Player::getKernel().getEngineHolds().setWake(&AndroidRuntime::wake);
    return JNI_VERSION_1_6;
}

// The platform phase of the process runs once the first activity exists. The callbacks that the runtime leaves out belong to the Java side of `HaylenActivity`, which reports the insets, the density, the orientation, the theme and the warnings of low memory itself, and keeps the state that outlives the process.
void AndroidRuntime::attach(GameActivity& gameActivity) {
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
    AndroidRuntime& runtime = Process::getCurrent().getCapabilities().get<AndroidRuntime>();
    gameActivity.instance = &runtime;
    runtime.start(&gameActivity);
}

// The plugin that holds the engine before any activity started the process, such as a service that a car binds to, starts the platform phase of the process itself.
jlong AndroidRuntime::hold(std::string reason) {
    Player::launchProcess(core::Kernel::Phase::Platform);
    auto owner = std::make_unique<core::LifetimeSource>();
    Player::getKernel().getEngineHolds().hold(std::move(reason), owner->getLifetime());
    return reinterpret_cast<jlong>(owner.release());
}

// The frame thread notices the end of the hold in its next frame or tick, which the message brings forward.
void AndroidRuntime::release(jlong handle) noexcept {
    std::unique_ptr<core::LifetimeSource>(reinterpret_cast<core::LifetimeSource*>(handle)).reset();
    Process::getCurrent().getCapabilities().get<AndroidRuntime>().messages.push(AndroidMessageQueue::Signal::Held);
}

void AndroidRuntime::wake() {
    Process::getCurrent().getCapabilities().get<AndroidRuntime>().start(nullptr);
}

std::uint64_t AndroidRuntime::runOnFrameThread(std::function<void()> task) {
    const std::scoped_lock lock(threadMutex);
    if (running) {
        return messages.push(AndroidMessageQueue::Task{.run = std::move(task)});
    }

    task();
    return 0;
}

// Only a frame thread that runs plays an app, so an event that comes while it stopped goes nowhere, as every event without an app does.
void AndroidRuntime::postWindowEvent(Event event) {
    const std::scoped_lock lock(threadMutex);
    if (!running) {
        return;
    }

    // clang-format off
    messages.push(AndroidMessageQueue::Task{.run = [event]() mutable {
        const float scale = NativeWindow::getScale();
        event.position = event.position * scale;
        event.delta = event.delta * scale;
        event.keyboardFrame = {event.keyboardFrame.x * scale, event.keyboardFrame.y * scale, event.keyboardFrame.width * scale, event.keyboardFrame.height * scale};
        Player::handleEvent(event);
    }});
    // clang-format on
}

// A frame thread that runs takes the new activity or the news of the hold, and one that stopped is joined and started again, which waits for the end of the app that it was stopping.
void AndroidRuntime::start(GameActivity* first) {
    const std::scoped_lock lock(threadMutex);
    if (running) {
        if (first != nullptr) {
            attaching = true;
            messages.push(AndroidMessageQueue::Attached{.activity = first});
        } else {
            messages.push(AndroidMessageQueue::Signal::Held);
        }

        return;
    }

    if (thread.joinable()) {
        thread.join();
    }

    starting = first;
    stopping = false;
    ended = false;
    started = false;
    quitRequested = false;
    quitOrdered = false;
    frameRequested = false;
    running = true;
    thread = std::thread(&AndroidRuntime::run, this);
}

void AndroidRuntime::onResume(GameActivity* gameActivity) {
    BoundaryGuard::run(__func__, [&] { from(gameActivity).messages.push(AndroidMessageQueue::Signal::Resumed); });
}

void AndroidRuntime::onPause(GameActivity* gameActivity) {
    BoundaryGuard::run(__func__, [&] { from(gameActivity).messages.push(AndroidMessageQueue::Signal::Paused); });
}

// GameActivity frees itself once this returns, so the frame thread lets go of the activity first, and ends the app and itself when no hold keeps the engine.
void AndroidRuntime::onDestroy(GameActivity* gameActivity) {
    // clang-format off
    BoundaryGuard::run(__func__, [&] {
        AndroidRuntime& runtime = from(gameActivity);
        gameActivity->instance = nullptr;
        const bool relaunching = runtime.parts.activity->isRelaunching(gameActivity->javaGameActivity);
        runtime.messages.waitHandled(runtime.messages.push(AndroidMessageQueue::Detached{.activity = gameActivity, .relaunching = relaunching}));
        const std::scoped_lock lock(runtime.threadMutex);
        if (!runtime.running && runtime.thread.joinable()) {
            runtime.thread.join();
        }
    });
    // clang-format on
}

// The focus of the window changes while a dialog or the notification shade covers the app, in order with the input, so the axes of controllers that it releases never come back from an event before it.
void AndroidRuntime::onWindowFocusChanged(GameActivity* gameActivity, bool focused) {
    BoundaryGuard::run(__func__, [&] { from(gameActivity).messages.push(focused ? AndroidMessageQueue::Signal::FocusGained : AndroidMessageQueue::Signal::FocusLost); });
}

// A new window has the size of its view until the runtime sizes its buffers.
void AndroidRuntime::onNativeWindowCreated(GameActivity* gameActivity, ANativeWindow* nativeWindow) {
    BoundaryGuard::run(__func__, [&] { from(gameActivity).messages.push(AndroidMessageQueue::Window{.window = nativeWindow, .width = ANativeWindow_getWidth(nativeWindow), .height = ANativeWindow_getHeight(nativeWindow)}); });
}

void AndroidRuntime::onNativeWindowResized(GameActivity* gameActivity, ANativeWindow* nativeWindow, std::int32_t width, std::int32_t height) {
    BoundaryGuard::run(__func__, [&] { from(gameActivity).messages.push(AndroidMessageQueue::Window{.window = nativeWindow, .width = width, .height = height}); });
}

// Android destroys the window once this returns, so the frame thread lets go of it first.
void AndroidRuntime::onNativeWindowDestroyed(GameActivity* gameActivity, ANativeWindow*) {
    // clang-format off
    BoundaryGuard::run(__func__, [&] {
        AndroidRuntime& runtime = from(gameActivity);
        runtime.messages.waitHandled(runtime.messages.push(AndroidMessageQueue::Signal::WindowDestroyed));
    });
    // clang-format on
}

// The history of a motion event lives in buffers that GameActivity reuses for the next event, so the copy keeps only its current axes.
bool AndroidRuntime::onTouchEvent(GameActivity* gameActivity, const GameActivityMotionEvent* event) {
    // clang-format off
    return BoundaryGuard::run(__func__, false, [&]() -> bool {
        GameActivityMotionEvent copy = *event;
        copy.historySize = 0;
        copy.historicalEventTimesMillis = nullptr;
        copy.historicalEventTimesNanos = nullptr;
        copy.historicalAxisValues = nullptr;
        from(gameActivity).messages.push(copy);
        return true;
    });
    // clang-format on
}

// The UI thread answers at once whether the app takes a key, and a key that the app leaves goes on to the views and the system, such as back, which reaches the app through the back callback of the activity.
bool AndroidRuntime::onKey(GameActivity* gameActivity, const GameActivityKeyEvent* event) {
    // clang-format off
    return BoundaryGuard::run(__func__, false, [&]() -> bool {
        AndroidKeyClaims::Action action = AndroidKeyClaims::Action::Release;
        if (event->action == AKEY_EVENT_ACTION_DOWN) {
            action = event->repeatCount == 0 ? AndroidKeyClaims::Action::Press : AndroidKeyClaims::Action::Repeat;
        } else if (event->action != AKEY_EVENT_ACTION_UP) {
            return false;
        }

        AndroidRuntime& runtime = from(gameActivity);
        if (!runtime.keys.take(event->keyCode, action, AndroidInputEvents::wantsKey(*event))) {
            return false;
        }

        runtime.messages.push(*event);
        return true;
    });
    // clang-format on
}

int AndroidRuntime::onMessages(int, int, void* data) {
    // clang-format off
    return BoundaryGuard::run(__func__, 1, [&]() -> int {
        static_cast<AndroidRuntime*>(data)->handleMessages();
        return 1;
    });
    // clang-format on
}

// The Choreographer stamps the frame with the monotonic clock, which the ticks of a paused app read too.
void AndroidRuntime::onFrameCallback(std::int64_t frameNanoseconds, void* data) {
    // clang-format off
    BoundaryGuard::run(__func__, [&] {
        AndroidRuntime& runtime = *static_cast<AndroidRuntime*>(data);
        runtime.frameRequested = false;
        if (runtime.stopping || !runtime.pacer.isDrawing()) {
            return;
        }

        runtime.requestFrame();
        const double now = static_cast<double>(frameNanoseconds) / 1.0e9;
        if (runtime.frameRate.takeFrame(now)) {
            runtime.drawFrame(now);
        }
    });
    // clang-format on
}

// The window is installed before the player opens the app, and an app that a hold starts hears that it has no window before it starts. Devices before Android 10 lack `AChoreographer_postFrameCallback64` and draw a frame per turn of the loop instead, which the swap of each frame paces.
void AndroidRuntime::run() {
    pthread_setname_np(pthread_self(), "haylen-frame");
    looper = ALooper_prepare(0);
    ALooper_addFd(looper, messages.getDescriptor(), ALOOPER_POLL_CALLBACK, ALOOPER_EVENT_INPUT, &onMessages, this);
    postFrameCallback = reinterpret_cast<PostFrameCallback>(dlsym(RTLD_DEFAULT, "AChoreographer_postFrameCallback64"));
    if (postFrameCallback != nullptr) {
        choreographer = AChoreographer_getInstance();
    }

    setWindowFrameRate = reinterpret_cast<SetWindowFrameRate>(dlsym(RTLD_DEFAULT, "ANativeWindow_setFrameRate"));

    Process::getCurrent().setWindow(&window);
    window.setRunning(true);
    // Android starts apps without a command line, so a debuggable app takes the development server from the intent that launched it, and every app takes its launch arguments from that intent.
    std::vector<std::string> arguments{"haylen"};
    if (std::string server = parts.activity->getDevelopmentServer(); !server.empty()) {
        arguments.emplace_back("--dev-server");
        arguments.push_back(std::move(server));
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
    AndroidGamepads::enableAxes();
    AndroidMouseWheel::enableAxes();
    AndroidInputEvents::enableAxes();

    // The audio library of the engine plays through the audio device of Android, the activity closes after a failure that no app recovers from, and the debugger may halt the frame thread, which runs apart from the UI thread of the activity.
    Player::create(static_cast<int>(argv.size()), argv.data(), {.audioDevice = true, .keepsWindowAfterFailure = false, .overlaysEveryPackage = false, .canHaltFrames = true});
    const core::AppConfig::Window& config = Player::getOpeningConfig().window;
    window.setMaxPixelDensity(config.maxPixelDensity);
    graphics.configure({.sampleCount = config.sampleCount, .vsync = config.vsync});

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
    graphics.release();
    window.setRunning(false);
    Process::getCurrent().setWindow(nullptr);
    ALooper_removeFd(looper, messages.getDescriptor());
}

// A display of a plugin that shows the app draws its frames at the refresh of the display, also without an activity.
void AndroidRuntime::loop() {
    while (!isDone()) {
        pacer.setDisplayShown(Process::getCurrent().getProvidedDisplays().hasForeground());
        if (choreographer != nullptr) {
            requestFrame();
            ALooper_pollOnce(tick(), nullptr, nullptr, nullptr);
            continue;
        }

        // A frame that presented nothing, such as one of an app that redraws on change while nothing changed, left no swap to pace the next one, so the refresh of the display paces it.
        const double now = getTime();
        FrameRateGate& gate = frameRate.getTarget() == 0 && !Player::isDrawing() ? refreshRate : frameRate;
        if (pacer.isDrawing() && gate.takeFrame(now)) {
            drawFrame(now);
        }

        ALooper_pollOnce(pacer.isDrawing() ? static_cast<int>(std::ceil(gate.getWaitSeconds(getTime()) * 1000.0)) : tick(), nullptr, nullptr, nullptr);
    }
}

// The frame thread stops once the app ended or no activity and no hold keep it, which the lock decides together with a new hold, so a hold that comes as the thread stops starts it again.
bool AndroidRuntime::isDone() {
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

void AndroidRuntime::handleMessages() {
    messages.quiet();
    AndroidMessageQueue::Message message;
    while (messages.pop(message)) {
        if (const auto* signal = std::get_if<AndroidMessageQueue::Signal>(&message.payload)) {
            handle(*signal);
        } else if (const auto* change = std::get_if<AndroidMessageQueue::Window>(&message.payload)) {
            openWindow(*change);
        } else if (const auto* attached = std::get_if<AndroidMessageQueue::Attached>(&message.payload)) {
            attachActivity(*attached->activity);
        } else if (const auto* detached = std::get_if<AndroidMessageQueue::Detached>(&message.payload)) {
            detachActivity(*detached);
        } else if (const auto* task = std::get_if<AndroidMessageQueue::Task>(&message.payload)) {
            task->run();
        } else if (const auto* motion = std::get_if<GameActivityMotionEvent>(&message.payload)) {
            AndroidInputEvents::dispatchMotion(*motion, *parts.gamepads);
        } else if (const auto* key = std::get_if<GameActivityKeyEvent>(&message.payload)) {
            AndroidInputEvents::dispatchKey(*key, *parts.gamepads);
        }
    }

    messages.markHandled();
}

// The app hears every change of the lifecycle, also before it starts, so it starts in the state that the activity is in.
void AndroidRuntime::handle(AndroidMessageQueue::Signal signal) {
    switch (signal) {
    case AndroidMessageQueue::Signal::Resumed:
        pacer.setResumed(true);
        Player::handleEvent({.type = Event::Type::Resumed});
        break;
    case AndroidMessageQueue::Signal::Paused:
        pacer.setResumed(false);
        Player::handleEvent({.type = Event::Type::Suspended});
        break;
    case AndroidMessageQueue::Signal::FocusGained:
        Player::handleEvent({.type = Event::Type::FocusGained});
        break;
    case AndroidMessageQueue::Signal::FocusLost:
        // Android sends the axes of controllers only to the window with the focus, so a stick released while another window has it would keep its last value.
        parts.gamepads->releaseAxes();
        Player::handleEvent({.type = Event::Type::FocusLost});
        break;
    case AndroidMessageQueue::Signal::WindowDestroyed:
        closeWindow();
        break;
    case AndroidMessageQueue::Signal::Held:
        break;
    }
}

// An activity that comes while the app runs without one gives it its window again.
void AndroidRuntime::attachActivity(GameActivity& attached) {
    {
        const std::scoped_lock lock(threadMutex);
        attaching = false;
    }

    activity = &attached;
    Player::handleEvent({.type = Event::Type::WindowAttached});
}

// An activity that goes while a hold lasts or whose successor comes leaves the app running without a window. The successor of an activity that relaunches comes at once, so the app waits for it with its state. Otherwise the app ends here, while the Java side of the activity that it may still call is there, and the frame thread stops. An older activity that goes after a newer one attached changes nothing.
void AndroidRuntime::detachActivity(const AndroidMessageQueue::Detached& detached) {
    if (activity != detached.activity) {
        return;
    }

    activity = nullptr;
    {
        const std::scoped_lock lock(threadMutex);
        if (detached.relaunching && !ended) {
            attaching = true;
        }

        if (attaching || (!ended && Player::getKernel().getEngineHolds().isHeld())) {
            Player::handleEvent({.type = Event::Type::WindowDetached});
            return;
        }

        running = false;
        stopping = true;
    }

    end();
}

// A window that the app cannot draw into ends the app, which explains why in the log.
void AndroidRuntime::openWindow(const AndroidMessageQueue::Window& message) {
    const bool resized = window.getNative() == message.window;
    window.open(*message.window, message.width, message.height);
    pacer.setWindow(true);

    if (!resized) {
        voteFrameRate();
        refreshRate.setTarget(static_cast<int>(std::lround(getHighestRefreshRate())));
        try {
            graphics.attachWindow(Player::getGpuDevice());
        } catch (const std::exception& error) {
            core::Log::error("The app cannot draw into the window of the activity. {}", error.what());
            quit();
            finishFrame();
            return;
        }
    }

    // The player resizes the swapchain to the window before the app hears it.
    Player::handleEvent({.type = Event::Type::Resized});
}

void AndroidRuntime::closeWindow() {
    graphics.detachWindow(Player::getGpuDevice());
    window.close();
    pacer.setWindow(false);
}

void AndroidRuntime::requestFrame() {
    if (frameRequested || ended || !pacer.isDrawing()) {
        return;
    }

    postFrameCallback(choreographer, &onFrameCallback, this);
    frameRequested = true;
}

void AndroidRuntime::setMaxPixelDensity(float cap) {
    window.setMaxPixelDensity(cap);
    window.refresh();
}

void AndroidRuntime::setFrameRate(int framesPerSecond) {
    frameRate.setTarget(framesPerSecond);
    voteFrameRate();
}

// Android picks the refresh of the display among the modes of its resolution from the votes of the windows, and a window without a vote may stay at 60 hertz on a display that refreshes faster, so a window without a frame rate votes for the highest refresh of its display.
void AndroidRuntime::voteFrameRate() {
    ANativeWindow* nativeWindow = window.getNative();
    if (setWindowFrameRate == nullptr || nativeWindow == nullptr) {
        return;
    }

    float rate = static_cast<float>(frameRate.getTarget());
    if (rate == 0.0F) {
        rate = getHighestRefreshRate();
    }

    if (setWindowFrameRate(nativeWindow, rate, ANATIVEWINDOW_FRAME_RATE_COMPATIBILITY_DEFAULT) != 0) {
        core::Log::warning("Android refused the frame rate {} of the window.", rate);
    }
}

// The highest refresh among the modes of the display of the window, or 0 when the window lies on no display that Android lists.
float AndroidRuntime::getHighestRefreshRate() const {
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

void AndroidRuntime::startApp() {
    started = true;
    pacer.setStarted(true);
    Player::initialize();
}

// The app of an activity starts with the first frame, when the activity first shows its window.
void AndroidRuntime::drawFrame(double now) {
    if (ended) {
        return;
    }

    if (!started) {
        startApp();
    }

    parts.outputs->beginFrame();
    Player::frame(pacer.takeElapsed(now));
    parts.outputs->endFrame();
    finishFrame();
}

// Runs the tick of a paused app once it is due, whose suspended app draws nothing, and returns how long the loop may wait for messages.
int AndroidRuntime::tick() {
    const double now = getTime();
    if (pacer.takeTick(now)) {
        parts.outputs->beginFrame();
        Player::frame(pacer.takeElapsed(now));
        parts.outputs->endFrame();
        finishFrame();
    }

    return pacer.getWaitMilliseconds(getTime());
}

// A quit ends the app and finishes the activity, whose destruction then ends the frame thread, which stops at once without an activity. The process lives on, since an exit would run the destructors of static objects while the threads of Android still use them.
void AndroidRuntime::finishFrame() {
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
void AndroidRuntime::reportBack() {
    const bool captured = !Player::isBackToSystem() || parts.textInput->isEditing();
    if (captured == backReported) {
        return;
    }

    backReported = captured;
    parts.activity->captureBack(captured);
}

void AndroidRuntime::end() {
    if (ended) {
        return;
    }

    ended = true;
    pacer.setStarted(false);
    Player::cleanup();
}

double AndroidRuntime::getTime() noexcept {
    timespec now{};
    clock_gettime(CLOCK_MONOTONIC, &now);
    return static_cast<double>(now.tv_sec) + static_cast<double>(now.tv_nsec) / 1.0e9;
}

} // namespace haylen::platform

extern "C" {

// GameActivity starts the native side of each activity here, and the Java side keeps the state that outlives the process, so the native side ignores the saved state.
JNIEXPORT void GameActivity_onCreate(GameActivity* activity, void*, size_t) {
    haylen::platform::BoundaryGuard::run(__func__, [&] { haylen::platform::AndroidRuntime::attach(*activity); });
}
}
