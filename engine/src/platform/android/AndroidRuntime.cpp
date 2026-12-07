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
#include <variant>
#include <vector>

#include "gpu/DeviceFactory.hpp"
#include "haylen/core/AppConfig.hpp"
#include "haylen/core/Log.hpp"
#include "haylen/platform/Display.hpp"
#include "platform/BoundaryGuard.hpp"
#include "platform/CrashGuard.hpp"
#include "platform/Player.hpp"
#include "platform/Services.hpp"
#include "platform/android/AndroidDisplays.hpp"
#include "platform/android/AndroidGamepads.hpp"
#include "platform/android/AndroidHost.hpp"
#include "platform/android/AndroidInputEvents.hpp"
#include "platform/android/AndroidOutputs.hpp"
#include "platform/android/AndroidServices.hpp"
#include "platform/android/JavaBridge.hpp"

namespace haylen::platform {

AndroidRuntime::AndroidRuntime(GameActivity& gameActivity) : activity(gameActivity), window(gameActivity), graphics(window) {}

// The plugins of the process start as the library loads, and a process that ends before its first app closes the activity where that app would start.
jint AndroidRuntime::load(JavaVM& vm) {
    CrashGuard::install();
    Services::install(AndroidServices::create());
    const jint version = JavaBridge::load(&vm);
    Player::launchProcess(core::Kernel::Phase::Early);
    return version;
}

// The platform phase of the process runs once the first activity exists. The callbacks that the runtime leaves out belong to the Java side of `HaylenActivity`, which reports the insets, the density, the orientation, the theme and the warnings of low memory itself, and keeps the state that outlives the process.
void AndroidRuntime::create(GameActivity& gameActivity) {
    Player::launchProcess(core::Kernel::Phase::Platform);
    auto runtime = std::make_unique<AndroidRuntime>(gameActivity);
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

    AndroidRuntime& started = *runtime;
    gameActivity.instance = runtime.release();
    started.thread = std::thread(&AndroidRuntime::run, &started);
}

void AndroidRuntime::onResume(GameActivity* gameActivity) {
    BoundaryGuard::run(__func__, [&] { from(gameActivity).messages.push(AndroidMessageQueue::Signal::Resumed); });
}

void AndroidRuntime::onPause(GameActivity* gameActivity) {
    BoundaryGuard::run(__func__, [&] { from(gameActivity).messages.push(AndroidMessageQueue::Signal::Paused); });
}

// GameActivity frees itself once this returns, so the frame thread ends the app and itself first.
void AndroidRuntime::onDestroy(GameActivity* gameActivity) {
    // clang-format off
    BoundaryGuard::run(__func__, [&] {
        const std::unique_ptr<AndroidRuntime> runtime(&from(gameActivity));
        gameActivity->instance = nullptr;
        runtime->messages.push(AndroidMessageQueue::Signal::Destroyed);
        runtime->thread.join();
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

// The player reads the bundled package through the activity, so the window is installed first. Devices before Android 10 lack `AChoreographer_postFrameCallback64` and draw a frame per turn of the loop instead, which the swap of each frame paces.
void AndroidRuntime::run() {
    pthread_setname_np(pthread_self(), "haylen-frame");
    looper = ALooper_prepare(0);
    ALooper_addFd(looper, messages.getDescriptor(), ALOOPER_POLL_CALLBACK, ALOOPER_EVENT_INPUT, &onMessages, this);
    postFrameCallback = reinterpret_cast<PostFrameCallback>(dlsym(RTLD_DEFAULT, "AChoreographer_postFrameCallback64"));
    if (postFrameCallback != nullptr) {
        choreographer = AChoreographer_getInstance();
    }

    setWindowFrameRate = reinterpret_cast<SetWindowFrameRate>(dlsym(RTLD_DEFAULT, "ANativeWindow_setFrameRate"));

    NativeWindow::install(&window);
    window.setRunning(true);
    // Android starts apps without a command line, so a debuggable app takes the development server from the intent that launched it, and every app takes its launch arguments from that intent.
    std::vector<std::string> arguments{"haylen"};
    if (std::string server = JavaBridge::getDevelopmentServer(); !server.empty()) {
        arguments.emplace_back("--dev-server");
        arguments.push_back(std::move(server));
    }

    const std::vector<std::string> launchArguments = JavaBridge::getLaunchArguments();
    if (!launchArguments.empty()) {
        arguments.emplace_back("--");
        arguments.insert(arguments.end(), launchArguments.begin(), launchArguments.end());
    }

    std::vector<char*> argv;
    for (std::string& argument : arguments) {
        argv.push_back(argument.data());
    }

    Player::create(static_cast<int>(argv.size()), argv.data(), std::make_unique<AndroidHost>(*this));
    const core::AppConfig::Window& config = Player::getOpeningConfig().window;
    window.setMaxPixelDensity(config.maxPixelDensity);
    graphics.configure(Player::getGraphicsApis(), {.sampleCount = config.sampleCount, .vsync = config.vsync});

    loop();

    end();
    graphics.release();
    window.setRunning(false);
    NativeWindow::install(nullptr);
    ALooper_removeFd(looper, messages.getDescriptor());
}

void AndroidRuntime::loop() {
    while (!stopping) {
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

void AndroidRuntime::handleMessages() {
    messages.quiet();
    AndroidMessageQueue::Message message;
    std::uint64_t handled = 0;
    while (messages.pop(message)) {
        handled = message.sequence;

        if (const auto* signal = std::get_if<AndroidMessageQueue::Signal>(&message.payload)) {
            handle(*signal);
        } else if (const auto* change = std::get_if<AndroidMessageQueue::Window>(&message.payload)) {
            openWindow(*change);
        } else if (const auto* motion = std::get_if<GameActivityMotionEvent>(&message.payload)) {
            AndroidInputEvents::dispatchMotion(*motion);
        } else if (const auto* key = std::get_if<GameActivityKeyEvent>(&message.payload)) {
            AndroidInputEvents::dispatchKey(*key);
        }
    }

    messages.markHandled(handled);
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
        AndroidGamepads::releaseAxes();
        Player::handleEvent({.type = Event::Type::FocusLost});
        break;
    case AndroidMessageQueue::Signal::WindowDestroyed:
        closeWindow();
        break;
    case AndroidMessageQueue::Signal::Destroyed:
        stopping = true;
        break;
    }
}

// A window that the app cannot draw into ends the app, which explains why in the log.
void AndroidRuntime::openWindow(const AndroidMessageQueue::Window& message) {
    const bool resized = window.getNative() == message.window;
    window.open(*message.window, message.width, message.height);
    pacer.setWindow(true);

    if (!resized) {
        voteFrameRate();
        refreshRate.setTarget(static_cast<int>(std::lround(getHighestRefreshRate())));
    }

    try {
        if (resized) {
            graphics.resizeWindow(Player::getGpuDevice());
        } else {
            graphics.attachWindow(Player::getGpuDevice());
        }
    } catch (const std::exception& error) {
        core::Log::error("The app cannot draw into the window of the activity. {}", error.what());
        quit();
        finishFrame();
        return;
    }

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
    graphics.resizeWindow(Player::getGpuDevice());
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
float AndroidRuntime::getHighestRefreshRate() {
    float rate = 0.0F;
    const std::string id = AndroidDisplays::getWindowDisplayId();
    for (const Display& display : AndroidDisplays::getDisplays()) {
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

// The app starts with the first frame, when the activity first shows its window.
void AndroidRuntime::drawFrame(double now) {
    if (ended) {
        return;
    }

    if (!started) {
        started = true;
        pacer.setStarted(true);
        Player::initialize();
    }

    replaceLostDevice();
    AndroidOutputs::beginFrame();
    Player::frame(pacer.takeElapsed(now));
    AndroidOutputs::endFrame();
    finishFrame();
}

// Runs the tick of a paused app once it is due, whose suspended app draws nothing, and returns how long the loop may wait for messages.
int AndroidRuntime::tick() {
    const double now = getTime();
    if (pacer.takeTick(now)) {
        replaceLostDevice();
        AndroidOutputs::beginFrame();
        Player::frame(pacer.takeElapsed(now));
        AndroidOutputs::endFrame();
        finishFrame();
    }

    return pacer.getWaitMilliseconds(getTime());
}

// A device that stopped working, after a reset of the GPU, a lost context or `VK_ERROR_DEVICE_LOST`, gives way to a new one, made through the order of graphics APIs again, on which the app starts again. A device gets one replacement, and a replacement that stops working too ends the app with the reason.
void AndroidRuntime::replaceLostDevice() {
    const gpu::Device* device = Player::getGpuDevice();
    if (device == nullptr || !graphics.isLost(*device)) {
        return;
    }

    if (const std::optional<std::string> failure = deviceRecovery.recordLoss(device->getApi())) {
        Player::fail(*failure);
        return;
    }

    graphics.loseDevice(device->getApi());
    Player::restart();
}

// A quit ends the app and finishes the activity, whose destruction then ends the frame thread. The process lives on, since an exit would run the destructors of static objects while the threads of Android still use them.
void AndroidRuntime::finishFrame() {
    if (quitRequested) {
        quitRequested = false;
        quitOrdered = true;
        Player::handleEvent({.type = Event::Type::QuitRequested});
    }

    if (!quitOrdered || ended) {
        return;
    }

    end();
    GameActivity_finish(&activity);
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
    haylen::platform::BoundaryGuard::run(__func__, [&] { haylen::platform::AndroidRuntime::create(*activity); });
}
}
