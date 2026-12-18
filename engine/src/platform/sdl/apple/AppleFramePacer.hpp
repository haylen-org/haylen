#pragma once

#include <cstdint>

#include <SDL3/SDL_events.h>

#include "haylen/core/EmbeddingClient.hpp"
#include "platform/sdl/FramePacer.hpp"

namespace haylen::platform::sdl {

// Paces the frames of an Apple app from the main run loop, whose thread then waits between the frames as the main thread of every native app does, while the main callbacks of SDL wait for events. While the window shows, a frame comes when the GPU device offers the next drawable of the window through the display link of its layer, or at a refresh of a display link of the pacer where the device has none, at the rate of the app or at every refresh. While a macOS window shows nothing, which no display paces, a frame comes from a timer, and UIKit stops the display links of an app in the background by itself. A UIKit window that lies in no scene shows on no screen and takes no frames from the pacer. Every frame of the display link may present.
class AppleFramePacer final : public FramePacer {
  public:
    // Starts the frames, which wake the main callbacks with events of a type of their own.
    AppleFramePacer();

    // Hears the reports of the player and paces the window through the device of each app that starts, and through nothing once the app stopped and its device is gone.
    static void hear(const core::EmbeddingClient::Report& report);

    // Paces through a display link while the window shows, and through the timer while a macOS window shows nothing or no screen shows it.
    void pace(int rate, int hiddenRate, bool hidden) override;

    // Moves the display link onto the screen that the window shows on now, and on UIKit follows whether the window lies in a scene.
    void followScreen() override;

    [[nodiscard]] bool receiveWake(const SDL_Event& event) override;
    [[nodiscard]] bool takeFrame() override;
    [[nodiscard]] bool beginFrame() override;
    void endFrame(bool presented) override;
    void skipFrame() override;
    void stop() override;

  private:
    std::uint32_t wakeType;
};

} // namespace haylen::platform::sdl
