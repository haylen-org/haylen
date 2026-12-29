#pragma once

#include <SDL3/SDL_events.h>
#include <SDL3/SDL_timer.h>
#include <SDL3/SDL_video.h>

#include <atomic>
#include <cstdint>
#include <memory>

#include "runtime/FrameCallbackGate.hpp"
#include "runtime/sdl/FramePacer.hpp"

struct wl_callback;
struct wl_interface;
struct wl_proxy;

namespace haylen::platform::sdl {
class Runtime;
}

namespace haylen::platform::sdl::linux {

// Paces the frames of a window of a Wayland session by the frame callbacks of its surface, the way the compositor tells a client that it would show a new frame, so the swapchain never waits for a compositor that holds its callbacks, such as one whose outputs sleep. A frame presents once the callback of the last frame that presented arrived, and the callbacks wake the main callbacks of SDL, which wait for events. Once the compositor holds the callbacks, a timer at the hidden rate wakes them too and plays frames that present nothing, so timers, the network and the audio of the app go on, as `FrameCallbackGate` decides. A window that the compositor suspends, which SDL reports as occluded, presents nothing until it shows again. The callbacks come from the library of Wayland that SDL loaded, through the surface that SDL made, on the queue that SDL dispatches.
class WaylandFramePacer final : public FramePacer {
  public:
    // Paces the window of the runtime in a Wayland session, and leaves the window of an X11 session to the rate of the main callbacks of SDL.
    static void attach(Runtime& runtime);

    ~WaylandFramePacer() override;

    // Ticks the timer at the hidden rate, which it keeps while the rate stays the same, and presents nothing while the compositor suspends the window, which SDL reports as hidden.
    void pace(int rate, int hiddenRate, bool hidden) override;

    // A Wayland surface takes its frame callbacks from any output that shows it.
    void followScreen() override;

    // The callback that a surface still owes goes with it, and the next frame asks the new surface for its own.
    void followWindow(SDL_Window* window) override;

    // Takes a wake event, which a tick of the timer sends with its own code.
    [[nodiscard]] bool receiveWake(const SDL_Event& event) override;

    [[nodiscard]] bool takeFrame() override;
    [[nodiscard]] std::uint64_t getFrameTime() const override;

    // Whether the frame that plays now may present, which asks the compositor for its callback.
    [[nodiscard]] bool beginFrame() override;

    // Ends a frame that may present, and commits the surface for its callback when it drew nothing, so the compositor still answers when it would show a frame.
    void endFrame(bool presented) override;

    // Keeps the callbacks coming through a refresh that the frame rate of the app skips, with a commit that holds no new frame.
    void skipFrame() override;

    // The callbacks and the timer end with the pacer.
    void stop() override;

  private:
    // The functions of the library of Wayland that SDL loaded, which the pacer finds without loading it again.
    struct Library {
        wl_proxy* (*marshal)(wl_proxy*, std::uint32_t, const wl_interface*, std::uint32_t, std::uint32_t, ...) = nullptr;
        int (*addListener)(wl_proxy*, void (**)(), void*) = nullptr;
        void (*destroy)(wl_proxy*) = nullptr;
        std::uint32_t (*getVersion)(wl_proxy*) = nullptr;
        const wl_interface* callbackInterface = nullptr;
    };

    static constexpr std::int32_t kTickCode = 1;

    WaylandFramePacer(const Library& functions, wl_proxy* windowSurface);

    // Makes the pacer of the window, or nothing outside a Wayland session.
    [[nodiscard]] static std::unique_ptr<WaylandFramePacer> create(SDL_Window* window);
    [[nodiscard]] static wl_proxy* findSurface(SDL_Window* window) noexcept;
    static void receiveCallback(void* data, wl_callback* callback, std::uint32_t time);
    [[nodiscard]] static double getSeconds() noexcept;
    static std::uint64_t tickTimer(void* data, SDL_TimerID timer, std::uint64_t interval);
    void push(std::int32_t code) noexcept;
    void setHiddenRate(int framesPerSecond);

    Library library;
    wl_proxy* surface = nullptr;
    std::uint32_t wakeType = 0;
    FrameCallbackGate gate;
    wl_proxy* pending = nullptr;
    bool frameDue = false;
    SDL_TimerID timer = 0;
    int timerRate = 0;
    // Whether a tick waits in the queue of SDL, so the timer thread adds no other.
    std::atomic<bool> tickPending = false;
};

} // namespace haylen::platform::sdl::linux
