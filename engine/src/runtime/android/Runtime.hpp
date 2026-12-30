#pragma once

#include <android/choreographer.h>
#include <android/looper.h>
#include <android/native_window.h>
#include <game-activity/GameActivity.h>
#include <jni.h>

#include <cstdint>
#include <functional>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <utility>

#include "haylen/platform/Ambient.hpp"
#include "haylen/platform/Event.hpp"
#include "runtime/FrameRateGate.hpp"
#include "runtime/FrameTimer.hpp"
#include "runtime/android/FramePacer.hpp"
#include "runtime/android/Graphics.hpp"
#include "runtime/android/KeyClaims.hpp"
#include "runtime/android/MessageQueue.hpp"
#include "runtime/android/Window.hpp"

namespace haylen::platform::android {

class Activity;
class Displays;
class FrameTransactions;
class Gamepads;
class Outputs;
class Plugins;
class TextInput;

// Plays the app of the process. Its frame thread runs while a `GameActivity` shows the app or a hold of the engine lasts: it creates the player as it starts, starts the app when the first activity first shows its window or at once for a hold, draws a frame for each refresh of the display while the activity is resumed and has a window or a display of a plugin shows the app, ticks the app otherwise, and ends the app when it quits, or once no activity is attached and no hold lasts. An activity that is destroyed while a hold lasts detaches from the app, which runs on without a window, and the next activity attaches to the same app. The callbacks of the activity run on the UI thread and reach the frame thread through a queue, in order with the input, and a callback that ends the window or the activity returns only once the frame thread let go of it. A quit finishes the activity like the back button does, and the process lives on, so a new activity or hold starts the frame thread anew.
class Runtime final {
  public:
    // The capabilities that the frame thread reaches: the activity of the Java side, the displays, the controllers, the outputs and the text input of the process, whose editing keeps back with the app, the plugins of the Java side, which stop once the app ends, and the transactions of the window of the activity.
    struct Parts {
        std::shared_ptr<Activity> activity;
        std::shared_ptr<Displays> displays;
        std::shared_ptr<Gamepads> gamepads;
        std::shared_ptr<Outputs> outputs;
        std::shared_ptr<const TextInput> textInput;
        std::shared_ptr<Plugins> plugins;
        std::shared_ptr<FrameTransactions> transactions;
    };

    explicit Runtime(Parts value);
    ~Runtime() = default;

    Runtime(const Runtime&) = delete;
    Runtime& operator=(const Runtime&) = delete;

    // Sets the process up as the library loads: the start of the process with the services of Android, the Java side, which `JNI_OnLoad` reaches while the class loader of the app is in reach, and the start of the app for the holds of the engine. Returns the JNI version, or `JNI_ERR` when the processor lacks an instruction of the build or the APK lacks a class.
    [[nodiscard]] static jint load(JavaVM& vm);

    // Attaches a new activity to the app of the process, which starts the frame thread when it does not run.
    static void attach(GameActivity& gameActivity);

    // Holds the engine for the reason until `release`, which `HaylenEngineHold` of the Java side calls, and returns the handle of the hold.
    [[nodiscard]] static jlong hold(std::string reason);
    static void release(jlong handle) noexcept;

    [[nodiscard]] Graphics& getGraphics() noexcept {
        return graphics;
    }

    // The Java object of the activity attached to the app, or null while none is, on the frame thread.
    [[nodiscard]] jobject getJavaActivity() const noexcept {
        return activity != nullptr ? activity->javaGameActivity : nullptr;
    }

    // End the app after the current frame and finish the activity, where a requested quit first tells the app that the window closes. They run on the frame thread.
    void requestQuit() noexcept {
        quitRequested = true;
    }

    void quit() noexcept {
        quitOrdered = true;
    }

    // Plays a frame every few refreshes of the display for a frame rate below its refresh, and asks Android for the refresh that suits the rate, or for the highest refresh of the display for 0. It runs on the frame thread.
    void setFrameRate(int framesPerSecond);

    // Whether the surfaces of the window and its outputs wait for the refresh of the display from now on.
    void setVsync(bool value) noexcept;

    // Caps the framebuffer pixels in each point of the window, or takes every pixel for 0, and reads the size of the window again.
    void setMaxPixelDensity(float cap);

    // Runs the task on the frame thread in order with the messages of the activity, or at once on this thread while the frame thread does not run, from any thread, and returns the sequence of its message for `waitHandled`, or 0 when it ran at once.
    std::uint64_t runOnFrameThread(std::function<void()> task);

    // Hands the activity the ambient mode of the screen of a watch and plays a frame for its change, from any thread.
    void changeAmbient(const Ambient& value);

    // Plays a frame of an app in the ambient mode, which the system asks for about once a minute, from any thread.
    void updateAmbient();

    // Hands the frame thread an event of another thread whose position, delta and keyboard frame are in pixels of the window, which it turns into framebuffer pixels at the scale that the window has as the event arrives, from any thread.
    void postWindowEvent(Event event);

    void waitHandled(std::uint64_t sequence) {
        messages.waitHandled(sequence);
    }

    // Whether the UI thread waits for the frame thread to let go of the window or the activity, from any thread.
    [[nodiscard]] bool isEnding() {
        return messages.isEnding();
    }

  private:
    using PostFrameCallback = void (*)(AChoreographer* choreographer, AChoreographer_frameCallback64 callback, void* data);
    using SetWindowFrameRate = std::int32_t (*)(ANativeWindow* nativeWindow, float frameRate, std::int8_t compatibility);

    // The nice value of the frame thread, the one that Android gives the main thread of the app on top.
    static constexpr int kFramePriority = -10;

    [[nodiscard]] static Runtime& from(GameActivity* gameActivity) noexcept {
        return *static_cast<Runtime*>(gameActivity->instance);
    }

    static void wake();
    static void onResume(GameActivity* gameActivity);
    static void onPause(GameActivity* gameActivity);
    static void onDestroy(GameActivity* gameActivity);
    static void onWindowFocusChanged(GameActivity* gameActivity, bool focused);
    static void onNativeWindowCreated(GameActivity* gameActivity, ANativeWindow* nativeWindow);
    static void onNativeWindowResized(GameActivity* gameActivity, ANativeWindow* nativeWindow, std::int32_t width, std::int32_t height);
    static void onNativeWindowDestroyed(GameActivity* gameActivity, ANativeWindow* nativeWindow);
    static bool onTouchEvent(GameActivity* gameActivity, const GameActivityMotionEvent* event);
    static bool onKey(GameActivity* gameActivity, const GameActivityKeyEvent* event);

    static int onMessages(int descriptor, int events, void* data);
    static void onFrameCallback(std::int64_t frameNanoseconds, void* data);

    // Hands the frame thread the end of a window or an activity from the UI thread, and returns once the frame thread let go of it or stopped.
    void finishWith(const MessageQueue::Payload& payload);
    void start(GameActivity* first);
    void run();
    static void raisePriority();
    void openApp();
    void loop();
    [[nodiscard]] bool isDone();
    void handleMessages();
    void handle(MessageQueue::Signal signal);
    void attachActivity(GameActivity& attached);
    void detachActivity(const MessageQueue::Detached& detached);
    void openWindow(const MessageQueue::Window& message);
    void closeWindow(const MessageQueue::WindowDestroyed& message);
    void letGoOfWindow();
    void requestFrame();
    void voteFrameRate();
    [[nodiscard]] gpu::Surface::Pacing describePacing() const;
    [[nodiscard]] float getHighestRefreshRate() const;
    void startApp();
    // Offers the frame driver of the process the frame of the time and draws the frame that it starts.
    void offerFrame(double now, std::uint64_t refreshTime = 0);
    void drawFrame(double seconds, std::uint64_t refreshTime = 0);
    [[nodiscard]] int tick();
    void finishFrame();
    void reportBack();
    void end();
    [[nodiscard]] static double getTime() noexcept;
    [[nodiscard]] double takeElapsed(double now) noexcept;

    Window window;
    Graphics graphics;
    MessageQueue messages;

    // The frame thread, whether it runs, which a new activity and a new hold read to start it again once it stopped, and whether an activity that it has not taken yet waits for it or comes at once after a relaunch, which keeps it running.
    std::mutex threadMutex;
    std::thread thread;
    bool running = false;
    bool attaching = false;

    // The activity that the frame thread starts with, which only the thread that starts it writes before the frame thread runs.
    GameActivity* starting = nullptr;

    // The keys that the app took from the views, which only the UI thread reaches.
    KeyClaims keys;

    // What only the frame thread reaches: the activity attached to the app, its looper, the Choreographer that paces its frames from Android 10 on, and the state of the app.
    GameActivity* activity = nullptr;
    FramePacer pacer;
    FrameTimer timer;

    // The frames per second that the app asks for, or 0 for every refresh, which the window votes for while the frame driver of the process decides which frames play.
    int frameRate = 0;

    // Whether the frames of the window keep the pace of the display through the Android Frame Pacing library.
    bool pacesFrames = true;

    // Paces the frames that present nothing at the refresh of the display, on devices whose loop the swap of each frame paces instead of the Choreographer.
    FrameRateGate refreshRate;
    ALooper* looper = nullptr;
    AChoreographer* choreographer = nullptr;
    PostFrameCallback postFrameCallback = nullptr;

    // The vote of a window for the refresh of its display, from Android 11 on.
    SetWindowFrameRate setWindowFrameRate = nullptr;
    bool frameRequested = false;
    bool started = false;
    bool ended = false;
    bool stopping = false;
    bool quitRequested = false;
    bool quitOrdered = false;

    Parts parts;

    // Whether the activity last heard that the app takes the back button. Each activity starts with its back callback enabled, and every app that starts holds back until its first frame.
    bool backReported = true;
};

} // namespace haylen::platform::android
