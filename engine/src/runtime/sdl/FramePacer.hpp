#pragma once

#include <SDL3/SDL_events.h>
#include <SDL3/SDL_video.h>

#include <cstdint>

namespace haylen::platform::sdl {

// Plays the frames of the window of the runtime when the window system offers them, such as the display link of Apple platforms or the frame callbacks of a Wayland surface, while the main callbacks of SDL wait for events. Each frame wakes the main callbacks with an event of the pacer, and the iteration after it plays the frame.
class FramePacer {
  public:
    FramePacer() = default;
    FramePacer(const FramePacer&) = delete;
    FramePacer& operator=(const FramePacer&) = delete;
    FramePacer(FramePacer&&) = delete;
    FramePacer& operator=(FramePacer&&) = delete;
    virtual ~FramePacer() = default;

    // Paces at the frames per second of the app, or at every refresh for 0, and at the hidden rate at most while the window shows nothing.
    virtual void pace(int rate, int hiddenRate, bool hidden) = 0;

    // Follows the window onto the screen that shows it now.
    virtual void followScreen() = 0;

    // Follows the window that the runtime opened again for another graphics API, or lets go of the one that closes with null.
    virtual void followWindow(SDL_Window* window) = 0;

    // Takes an event that wakes the main callbacks for a frame of the pacer, and returns whether the event was one.
    [[nodiscard]] virtual bool receiveWake(const SDL_Event& event) = 0;

    // Whether a frame came since the runtime took the last one, which it takes.
    [[nodiscard]] virtual bool takeFrame() = 0;

    // The time of the frame that the runtime took last, in nanoseconds of the clock of SDL: when the display shows it where the window system tells that ahead, and otherwise when the frame came. The first one leaves out how late the system woke the app.
    [[nodiscard]] virtual std::uint64_t getFrameTime() const = 0;

    // Whether the frame that plays now may present.
    [[nodiscard]] virtual bool beginFrame() = 0;

    // Ends a frame that may present, with whether it drew.
    virtual void endFrame(bool presented) = 0;

    // Keeps the frames of the window system coming through a frame that the frame rate of the app skips.
    virtual void skipFrame() = 0;

    // Stops the frames, while the GPU device that may pace the window still lives.
    virtual void stop() = 0;
};

} // namespace haylen::platform::sdl
