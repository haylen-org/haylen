#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include <SDL3/SDL_events.h>
#include <SDL3/SDL_init.h>
#include <SDL3/SDL_mouse.h>
#include <SDL3/SDL_video.h>

#include "haylen/core/AppConfig.hpp"
#include "haylen/core/EmbeddingClient.hpp"
#include "haylen/platform/Display.hpp"
#include "haylen/platform/Event.hpp"
#include "haylen/platform/NativeHandlesClient.hpp"
#include "haylen/platform/Rumble.hpp"
#include "haylen/platform/Window.hpp"
#include "runtime/FrameTimer.hpp"
#include "runtime/Player.hpp"
#include "runtime/sdl/Events.hpp"
#include "runtime/sdl/FramePacer.hpp"
#include "runtime/sdl/HeldModifiers.hpp"
#include "runtime/sdl/OutputWindows.hpp"
#include "runtime/sdl/PostedEvents.hpp"
#include "runtime/sdl/Window.hpp"

#if defined(__APPLE__)
#include <TargetConditionals.h>
#endif
#if !defined(__APPLE__) || TARGET_OS_OSX
#include "runtime/sdl/Gamepads.hpp"
#endif
#if defined(_WIN32) || defined(__linux__)
#include "runtime/sdl/TextInput.hpp"
#endif

namespace haylen::platform::sdl {

struct Layer;

// Plays apps in the window that SDL opens, through the main callbacks of SDL, which run the same frames on the desktops, on the display link of UIKit and on the animation frames of the browser. It opens the window for the graphics API that starts first among the ones the app prefers, calls the player of the platform as the window opens, draws its frames, receives its events and closes, and hands the player the GPU device of that window.
class Runtime final {
  public:
    // What differs on each platform that SDL runs, which the entry of the platform hands the runtime. A part left empty keeps the behavior of SDL.
    struct Parts {
        // Prepares the process before SDL enters the main callbacks, such as the application of AppKit or UIKit or the awareness of Windows of the DPI of each monitor.
        std::function<void()> prepare{};
        // What the player of the platform allows.
        Player::Options player{.audioDevice = true, .canHaltFrames = true};
        // Whether the process plays on once the main callbacks returned, as a web page does, so the plugins of the process live as long as the page.
        bool playsOnAfterReturn = false;
        // Hears what the player does with its apps, such as the frame pacer of Apple platforms and the web page.
        std::function<void(const core::EmbeddingClient::Report& report)> hearPlayer{};
        // Hands SDL the mappings of the controllers that its list lacks once it started, on the desktops, whose systems map no controller themselves.
        std::function<void()> mapGamepads{};
        // Follows the runtime once SDL started, before the window opens, such as the frame pacer of Apple platforms.
        std::function<void(Runtime& runtime)> initialize{};
        // Takes the options of an app before its window opens, such as the orientations of an iPhone or iPad app.
        std::function<void(const core::AppConfig& config)> prepareWindow{};
        // Follows the runtime once its window opened, before the app starts, such as the application of AppKit or UIKit and the frame pacer of a Wayland session.
        std::function<void(Runtime& runtime)> start{};
        // Lets go of what the platform holds of the window before it closes, such as the compositor of a Wayland session and the providers of UI Automation.
        std::function<void()> releaseWindow{};
        // Follows every frame that played, such as the remote of an Apple TV.
        std::function<void()> followFrame{};
        // Follows the keyboard as it comes into the windows of the app or leaves them all, such as the screen readers of Linux.
        std::function<void(bool focused)> followFocus{};
        // Whether the native field that edits a text field of the UI holds the keyboard, whose keys then belong to that field alone, as on macOS.
        std::function<bool()> isTextFieldFocused{};
        // Whether the scrolls of the wheel that SDL reads reach the app, where the platform does not read the scrolls on its own, as macOS and the page do.
        bool readsWheel = true;
        // Whether the files that SDL reports as dropped on the window reach the app, where the platform does not take them on its own, as the page does in both of its modes.
        bool readsDrops = true;
        // Whether the text that SDL reads reaches the app, where the app does not take it from a native field alone, as UIKit apps do.
        bool readsText = true;
        // Whether the frames of a window that shows follow the animation frames of a browser.
        bool followsAnimationFrames = false;
        // Whether the gamepads label their face buttons by the vendor of each controller, as the page does in both of its modes.
        bool labelsGamepadsByVendor = false;
        // The CSS selector of the canvas that SDL draws into, which only a page has.
        std::string canvasSelector{};
        // Counts the pixels of that canvas and sizes it.
        CanvasPixels canvas{};
        // Tells how many nanoseconds ago the refresh of the display began that the frame which starts now belongs to, where only the platform hears it, such as the page.
        std::function<std::uint64_t()> takeFrameAge{};
        // Finds the display of SDL that shows a display of the engine where the platform names its displays itself, such as the outputs of a Wayland session.
        std::function<SDL_DisplayID(const Display& display)> findDisplay{};
        // Follows the window of each output of the app as it shows and as its size or its display changes, such as the screen readers of the desktops, which read the GUIs on an output in its window.
        std::function<void(std::uint32_t output, const OutputWindows::Followed& window)> followOutputWindow{};
        // Lets go of the window of an output before it closes.
        std::function<void(std::uint32_t output)> releaseOutputWindow{};
        // Whether a desktop window shows at once instead of with the first complete frame of the app, such as the window of a Wayland session, which takes frames only once it shows.
        std::function<bool()> showsWindowAtOnce{};
        // Brings the window forward for a link that opens the app, restored when it is minimized, on a desktop whose system leaves that to the app. The system may refuse, such as Windows, whose taskbar then blinks.
        std::function<void()> raiseWindow{};
        // Puts a new Metal layer in the place of the one that the window draws into and returns it, for the device that replaces a lost one, on Apple platforms, or returns null while that layer still offers drawables.
        std::function<void*(SDL_MetalView view)> renewMetalLayer{};
        // Readies what the window opens in for a graphics API, once the window before it closed, such as the canvas of a page, which gives the context of one graphics API alone.
        std::function<void(gpu::Api api)> readyWindow{};
    };

    // Plays the command line with the parts of the platform that the layer of the process holds until the window closes, once the entry of the platform started the process with the layer among the capabilities of its runtime, and returns the status the process exits with. UIKit and the browser keep running the frames once it returns.
    static int run(int argc, char** argv);

    // Enters the main callbacks of SDL with the command line of the process, as `run` does, for a platform that starts the app on its own, such as UIKit for a hold of the engine that comes before any scene.
    static int enterMainCallbacks();

    // The runtime of the process while its window lives, which the application delegate of macOS reaches when the system asks the app to quit.
    [[nodiscard]] static Runtime* find() noexcept;

    // Plays with the parts that the layer of the process holds.
    explicit Runtime(const Parts& parts);

    [[nodiscard]] Window& getWindow() noexcept {
        return window;
    }

    [[nodiscard]] bool isTransparent() const noexcept {
        return transparent;
    }

    // Whether the window system takes the frame that plays next, which only a Wayland session turns off.
    [[nodiscard]] bool isTakingFrames() const noexcept {
        return takingFrames;
    }

    // Shows the cursor of the system over the window, which SDL makes the first time the app shows it.
    void showCursor(platform::Window::Cursor value);

    // Whether the relative moves of SDL are the counts of the mouse without the acceleration of the system, which the moves of the window then report as their raw delta.
    void setRawMotion(bool value) noexcept {
        rawMotion = value;
    }

    // Runs the task on the main thread in the next iteration of the main callbacks, for `haylen.platform.MainThread`, from the main thread that plays the frames. Throws `std::runtime_error` while no window plays.
    static void postToMain(std::function<void()> task);

    // The handles of the window that plays, for `haylen.platform.NativeHandles`, with no window while none plays.
    [[nodiscard]] static NativeHandlesClient::Handles getNativeHandles();

#if !defined(__APPLE__) || TARGET_OS_OSX
    [[nodiscard]] Gamepads& getGamepads() noexcept {
        return gamepads;
    }

    // Read, rumble and run the motion of the controllers of the runtime that plays, for `haylen.platform.Gamepads`. A process reads controllers only while its runtime plays, which runs every frame of the engine.
    static void pollGamepads(std::span<input::GamepadState> states);
    static void rumbleGamepad(std::size_t slot, const Rumble& rumble);
    static void setGamepadMotion(input::GamepadMotion::Sensors sensors);
#endif

    // Finds the display of SDL that shows a display of the engine. Throws `std::runtime_error` when no display of SDL shows it.
    [[nodiscard]] static SDL_DisplayID findDisplay(const Display& display);

    // Open, close and report the windows of the outputs of the app on the other displays of the desktop of the runtime that plays, for `haylen.platform.Outputs`, which the engine reaches only while its runtime plays. Opening returns the sentence that says why the window cannot open, or an empty text.
    [[nodiscard]] static std::string openOutput(std::uint32_t number, std::string_view display, const Output::Options& options);
    static void closeOutput(std::uint32_t number);
    [[nodiscard]] static OutputReport getOutputReport(std::uint32_t number);

#if defined(_WIN32) || defined(__linux__)
    // The text input of the runtime that plays, for `haylen.platform.TextInput`, which the engine reaches only while its runtime plays.
    [[nodiscard]] static TextInput& getPlayingTextInput() noexcept {
        return find()->textInput;
    }
#endif

    // Shows a window that opened hidden until the app drew its first complete frame.
    void showWhenComplete();

    // Ends the frames at the next iteration, which closes the window and ends the process of desktop apps.
    void close() noexcept {
        closing = true;
    }

    // Paces the iterations at the frames per second of the app, or at every refresh of the display for 0.
    void setFrameRate(int framesPerSecond);

    // Queues an event that the platform read on its own, in the order of the events of SDL, such as the scrolls of macOS trackpads with their phases.
    void post(const platform::Event& event);

    // Queues a scroll of the wheels and trackpads that the web page read over the canvas, in steps of a wheel or in points of the page for a precise device, with the modifiers held, at its time in the clock of the engine.
    static void scroll(math::Vec2 value, bool precise, input::KeyModifiers modifiers, std::uint64_t time);

    // Takes the modifiers that the web page names with the event that SDL hears next, since SDL counts only the keys that went down while the page had the keyboard.
    static void correctModifiers(input::KeyModifiers modifiers) noexcept;

    // Paces the frames of the window with the pacer of the window system, instead of the rate of the main callbacks of SDL.
    void setPacer(std::unique_ptr<FramePacer> value);

    // Follows the window onto the screen that shows it now.
    void followScreen();

    // Opens the window for a graphics API where `haylen.json` places it on the desktop.
    void openFor(gpu::Api api);

    // Closes the window, which opens again for the next graphics API.
    void closeWindow() noexcept;

    // Readies the contexts of OpenGL of the window and of the windows of the outputs, which share it, for the device that replaces a lost one.
    void renewContext();

    // Follows whether the window shows anything, which changes the pace of its frames.
    void followVisibility();

    // Routes each press of the back button of the platform as the system hands it over, so a press that the app does not take goes on to the system.
    void filterBack();

    // Asks the app to quit as the close button of its window does, which the app hears before its window closes and the frames end.
    void requestQuit();

    // Ends the app at once as its window closes, after telling it that the system asked it to quit, for the system that ends the process right after.
    void terminate();

    // Processes the events of the platform while the debugger halts the frame thread and returns whether the person or the system asks the app to quit.
    [[nodiscard]] bool pumpHaltedEvents();

    // Runs one frame from a timer of the platform while the frames of the window stop in the background, such as the display link of UIKit, for an app that plays audio there.
    void playBackgroundFrame();

    // Plays the frame that the pacer just offered, without the events that wait, while the window system holds the main callbacks, such as AppKit while the person drags an edge of the window.
    void playOfferedFrame();

    // Plays one frame outside the main callbacks with the events that wait for it, for a platform that plays the frames itself for a while, such as a session of WebXR on a page, and returns whether the app goes on.
    [[nodiscard]] bool playFrame();

  private:
    // The highest number of iterations per second while the window shows nothing, minimized or hidden, which the display no longer paces, so the app keeps running timers and network callbacks without spending a core.
    static constexpr int kHiddenRate = 60;

#if !defined(__APPLE__) || TARGET_OS_OSX
    static constexpr SDL_InitFlags kSubsystems = SDL_INIT_VIDEO | SDL_INIT_GAMEPAD;
#else
    // UIKit apps read their controllers through GameController, as `platform::apple::Gamepads` does, so SDL starts no gamepads there.
    static constexpr SDL_InitFlags kSubsystems = SDL_INIT_VIDEO;
#endif

    // The layer of the process, which holds the parts of the platform and the command line that a platform that starts the app on its own hands on as SDL does.
    [[nodiscard]] static Layer& getLayer();

    // The runtime whose window lives. Throws `std::logic_error` once the window closed.
    [[nodiscard]] static Runtime& getRunning();

    static int enter(int argc, char** argv);
    static SDL_AppResult onInitialize(void** state, int argc, char** argv);
    static SDL_AppResult onIterate(void* state);
    static bool SDLCALL onFilter(void* state, SDL_Event* event);
    static SDL_AppResult onEvent(void* state, SDL_Event* event);
    static void onQuit(void* state, SDL_AppResult result);
    static void listenToPlayer();
    [[nodiscard]] static bool isHiddenUntilComplete() noexcept;
    [[nodiscard]] static SDL_AppResult failStart(const std::string& reason);

    SDL_AppResult initialize(int argc, char** argv);
    [[nodiscard]] SDL_AppResult start();
    [[nodiscard]] bool openWindow();
    [[nodiscard]] SDL_AppResult iterate();
    [[nodiscard]] SDL_AppResult handle(const SDL_Event& event);
    void deliver(const SDL_Event& event);
    void quit() noexcept;
    [[nodiscard]] bool takes(const SDL_Event& event) const;
    [[nodiscard]] static bool isTextFieldFocused();
    [[nodiscard]] Events::Context getContext() const noexcept;
    void followWindow(const SDL_Event& event);
    void updateCallbackRate();
    void followPresents();
    [[nodiscard]] int getRefreshRate() const;

    // The refreshes per second of the display of the window, or 0 where the platform does not tell them, such as in a browser.
    [[nodiscard]] double getDisplayRate() const;
    [[nodiscard]] std::uint64_t takeFrameTime() const;
    [[nodiscard]] static SDL_SystemCursor toSystemCursor(platform::Window::Cursor cursor) noexcept;

    Window window;
    OutputWindows outputs;
    Events events;
#if !defined(__APPLE__) || TARGET_OS_OSX
    Gamepads gamepads;
#endif
#if defined(_WIN32) || defined(__linux__)
    TextInput textInput{window};
#endif
    FrameTimer timer;

    // The frames per second that the app asks for, or 0 for every refresh, which the pacer and the rate of the main callbacks follow while the frame driver of the process decides which of their frames play.
    int frameRate = 0;
    std::vector<platform::Event> translated;
    bool transparent = false;

    // Whether a link brings the window forward, as the platform and the app that the process installed say, since the links are those of that app.
    bool raisesForLinks = false;
    bool started = false;
    bool closing = false;
    bool takingFrames = true;
    bool rawMotion = false;

    // The cursors of the system, which SDL makes the first time the app shows each one.
    std::array<SDL_Cursor*, static_cast<std::size_t>(platform::Window::Cursor::NotAllowed) + 1> cursors{};

    // Whether the player of the process exists, which the runtime cleans up as it ends, also before the app started.
    bool playerCreated = false;

    // Whether the frames run at the rate of a window that shows nothing, and whether the last frame presented, whose present then paced the iterations.
    bool hidden = false;
    bool presenting = true;

    // The pacer of the window system, whose frames wake the main callbacks of SDL, or nothing where the rate of the main callbacks paces the frames.
    std::unique_ptr<FramePacer> pacer;

    // How the last frame that played outside the main callbacks as the pacer offered it ended, which the next iteration returns to SDL.
    SDL_AppResult offered = SDL_APP_CONTINUE;

    PostedEvents posted;
    HeldModifiers heldModifiers;

    // The works for the main thread that the next iteration runs, and the ones that the iteration runs, whose storage the next one reuses.
    std::vector<std::function<void()>> mainTasks;
    std::vector<std::function<void()>> runningMainTasks;
};

} // namespace haylen::platform::sdl
