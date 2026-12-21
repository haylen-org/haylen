#pragma once

#include <string>
#include <vector>

#include <SDL3/SDL_video.h>

#include "haylen/platform/Display.hpp"

namespace haylen::platform::sdl::linux {

// The displays of a Linux desktop, which a Wayland session keeps to its compositor, where SDL reads them, while X11 hands them to the services of the desktop with the ids and work areas of its own system.
class Displays final {
  public:
    [[nodiscard]] static std::vector<Display> read();

    // Throws `std::runtime_error` while the app has no window.
    [[nodiscard]] static std::string getWindowDisplayId();

    // Finds the display of SDL that shows a display of the engine, by the name of its output in a Wayland session and by its place on X11. Throws `std::runtime_error` when no display of SDL shows it.
    [[nodiscard]] static SDL_DisplayID find(const Display& display);
};

} // namespace haylen::platform::sdl::linux
