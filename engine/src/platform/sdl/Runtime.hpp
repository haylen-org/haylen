#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include <SDL3/SDL_events.h>
#include <SDL3/SDL_init.h>
#include <SDL3/SDL_mouse.h>

#include "gpu/DeviceFactory.hpp"
#include "haylen/core/AppConfig.hpp"
#include "haylen/gpu/Device.hpp"
#include "haylen/platform/Event.hpp"
#include "haylen/platform/Window.hpp"
#include "platform/FrameRateGate.hpp"
#include "platform/FrameTimer.hpp"
#include "platform/GraphicsStartup.hpp"
#include "platform/Player.hpp"
#include "platform/sdl/Events.hpp"
#include "platform/sdl/OutputWindows.hpp"
#include "platform/sdl/PostedEvents.hpp"
#include "platform/sdl/Window.hpp"

#if defined(__APPLE__)
#include <TargetConditionals.h>
#endif
#if !defined(__APPLE__) || TARGET_OS_OSX
#include "platform/sdl/Gamepads.hpp"
#endif
#if defined(_WIN32) || defined(__linux__)
#include "platform/sdl/TextInput.hpp"
#endif
#if defined(__linux__)
#include "platform/sdl/WaylandFramePacer.hpp"
#endif
#if defined(__APPLE__) && !TARGET_OS_OSX
#include "platform/SurfaceCheck.hpp"
#endif

namespace haylen::platform::sdl {

// Plays apps in the window that SDL opens, through the main callbacks of SDL, which run the same frames on the desktops, on the display link of UIKit and on the animation frames of the browser. It opens the window for the graphics API that starts first among the ones the app prefers, calls the player of the platform as the window opens, draws its frames, receives its events and closes, and hands the player the GPU device of that window.
class Runtime final {
  public:
    // Plays the command line until the window closes, once the entry of the platform started the process, and returns the status the process exits with. UIKit and the browser keep running the frames once it returns.
    static int run(int argc, char* argv[]);

    // The runtime of the process while its window lives, which the application delegate of macOS reaches when the system asks the app to quit.
    [[nodiscard]] static Runtime* find() noexcept {
        return running;
    }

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

#if !defined(__APPLE__) || TARGET_OS_OSX
    [[nodiscard]] Gamepads& getGamepads() noexcept {
        return gamepads;
    }

    // Read, rumble and run the motion of the controllers of the runtime that plays, for `haylen.platform.Gamepads`. A process reads controllers only while its runtime plays, which runs every frame of the engine.
    static void pollGamepads(std::span<input::GamepadState> states);
    static void rumbleGamepad(std::size_t slot, float low, float high, float seconds);
    static void setGamepadMotion(input::GamepadMotion::Sensors sensors);
#endif

#if !defined(__EMSCRIPTEN__) && (!defined(__APPLE__) || TARGET_OS_OSX)
    // Open, close and report the windows of the outputs of the app on the other displays of the desktop of the runtime that plays, for `haylen.platform.Outputs`, which the engine reaches only while its runtime plays. Opening returns the sentence that says why the window cannot open, or an empty text.
    [[nodiscard]] static std::string openOutput(std::uint32_t number, std::string_view display, const Output::Options& options);
    static void closeOutput(std::uint32_t number);
    [[nodiscard]] static OutputReport getOutputReport(std::uint32_t number);
#endif

#if defined(_WIN32) || defined(__linux__)
    // The text input of the runtime that plays, for `haylen.platform.TextInput`, which the engine reaches only while its runtime plays.
    [[nodiscard]] static TextInput& getPlayingTextInput() noexcept {
        return running->textInput;
    }
#endif

    // Hands over the GPU device that started with the window, or creates another one for the window, as an app that replaces the last one asks for it. Another one needs its graphics API prepared first, which `prepareDevice` reports.
    [[nodiscard]] std::unique_ptr<gpu::Device> createDevice();
    [[nodiscard]] bool prepareDevice();

    // Shows a window that opened hidden until the app drew its first complete frame.
    void showWhenComplete();

    // Ends the frames at the next iteration, which closes the window and ends the process of desktop apps.
    void close() noexcept {
        closing = true;
    }

    // Paces the iterations at the frames per second of the app, or at every refresh of the display for 0.
    void setFrameRate(int framesPerSecond);

    // Caps the framebuffer pixels in each point of the window, or takes every pixel for 0, and resizes the drawable of the GPU device after it.
    void setMaxPixelDensity(float cap);

    // Queues an event that the platform read on its own, in the order of the events of SDL, such as the scrolls of macOS trackpads with their phases.
    void post(const platform::Event& event);

    // Queues a scroll of the wheels and trackpads that the web page read over the canvas, in steps of a wheel or in points of the page for a precise device, with the bits of shift, control, alt and the super key held.
    static void scroll(math::Vec2 value, bool precise, int modifiers);

    // Asks the app to quit as the close button of its window does, which the app hears before its window closes and the frames end.
    void requestQuit();

    // Ends the app at once as its window closes, after telling it that the system asked it to quit, for the system that ends the process right after.
    void terminate();

    // Processes the events of the platform while the debugger halts the frame thread and returns whether the person or the system asks the app to quit.
    [[nodiscard]] bool pumpHaltedEvents();

#if defined(__APPLE__) && !TARGET_OS_OSX
    // Runs one frame from a timer of the platform while the display link of UIKit stops in the background, for an app that plays audio there.
    void playBackgroundFrame();

    // Runs the app as SDL does once the scene of its window connects, for a hold of the engine that comes before any such scene, such as the car display of CarPlay, with the command line of the process.
    static void enterForHold();
#endif

  private:
    // The window of the runtime as the graphics startup drives it, which places the window where `haylen.json` puts it on the desktop once it opens.
    class StartupWindow final : public GraphicsStartup::Window {
      public:
        explicit StartupWindow(sdl::Window& target) noexcept : window(target) {}

        [[nodiscard]] bool prepare(gpu::Device::Api api, bool renewed) override;
        [[nodiscard]] gpu::Device::Api getApi() const noexcept override;
        void open(gpu::Device::Api api) override;
        [[nodiscard]] bool hasArea() override;
        [[nodiscard]] std::unique_ptr<gpu::Device> createDevice(gpu::Device::Api api, bool renewed) override;
        void close() noexcept override;

      private:
        sdl::Window& window;
    };

    // The highest number of iterations per second while the window shows nothing, minimized or hidden, which the display no longer paces, so the app keeps running timers and network callbacks without spending a core.
    static constexpr int kHiddenRate = 60;

#if !defined(__APPLE__) || TARGET_OS_OSX
    static constexpr SDL_InitFlags kSubsystems = SDL_INIT_VIDEO | SDL_INIT_GAMEPAD;
#else
    // UIKit apps read their controllers through GameController, as `platform::AppleGamepads` does, so SDL starts no gamepads there.
    static constexpr SDL_InitFlags kSubsystems = SDL_INIT_VIDEO;
#endif

    static inline Runtime* running = nullptr;
#if defined(__APPLE__) && !TARGET_OS_OSX
    // The command line that the process ran with, which a hold of the engine that starts the app hands on as SDL does.
    static inline int launchCount = 0;
    static inline char** launchArguments = nullptr;
#endif

    static int enter(int argc, char* argv[]);
    static SDL_AppResult onInitialize(void** state, int argc, char* argv[]);
    static SDL_AppResult onIterate(void* state);
    static bool SDLCALL onFilter(void* state, SDL_Event* event);
    static SDL_AppResult onEvent(void* state, SDL_Event* event);
    static void onQuit(void* state, SDL_AppResult result);
    [[nodiscard]] static gpu::DeviceOptions getDeviceOptions() noexcept;
    [[nodiscard]] static Player::Options getPlayerOptions() noexcept;
    [[nodiscard]] static bool isHiddenUntilComplete() noexcept;
    [[nodiscard]] static SDL_AppResult failStart(const std::string& reason);

    SDL_AppResult initialize(int argc, char* argv[]);
    [[nodiscard]] SDL_AppResult start();
    [[nodiscard]] bool openWindow();
    [[nodiscard]] SDL_AppResult iterate();
    void recover();
    [[nodiscard]] SDL_AppResult handle(const SDL_Event& event);
    void deliver(const SDL_Event& event);
    void quit() noexcept;
    [[nodiscard]] bool takes(const SDL_Event& event) const noexcept;
    [[nodiscard]] Events::Context getContext() const noexcept;
    void followWindow(const SDL_Event& event);
    void followVisibility();
    void followDrawable();
    void updateCallbackRate();
    void followPresents();
    [[nodiscard]] int getRefreshRate() const;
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
    FrameRateGate frameRate;
    std::vector<platform::Event> translated;
    std::unique_ptr<gpu::Device> openedDevice;
    bool transparent = false;
    bool started = false;
    bool closing = false;
    bool takingFrames = true;

    // The cursors of the system, which SDL makes the first time the app shows each one.
    std::array<SDL_Cursor*, static_cast<std::size_t>(platform::Window::Cursor::NotAllowed) + 1> cursors{};

    // Whether the player of the process exists, which the runtime cleans up as it ends, also before the app started.
    bool playerCreated = false;

    // Whether the frames run at the rate of a window that shows nothing, and whether the last frame presented, whose present then paced the iterations.
    bool hidden = false;
    bool presenting = true;
#if defined(__APPLE__) && !TARGET_OS_OSX

    // The check of debug builds that the view and the drawable of the window cover the window at every frame.
    SurfaceCheck surfaceCheck;
#endif

#if defined(__APPLE__)

    // The events that wake the main callbacks for a frame of an Apple platform.
    std::uint32_t frameType = 0;
#endif

#if defined(__linux__)

    // The pacer of a window of a Wayland session, whose frames follow the frame callbacks of the compositor, and the events that wake the main callbacks for its frames.
    std::unique_ptr<WaylandFramePacer> waylandPacer;
    std::uint32_t waylandType = 0;
#endif

    PostedEvents posted;
};

} // namespace haylen::platform::sdl
