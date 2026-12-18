#pragma once

#include <string>
#include <vector>

#include "haylen/platform/Display.hpp"

namespace haylen::platform::sdl {

// The displays of a Linux desktop, which a Wayland session keeps to its compositor, where SDL reads them, while X11 hands them to the services of the desktop with the ids and work areas of its own system.
class LinuxDisplays final {
  public:
    [[nodiscard]] static std::vector<Display> read();

    // Throws `std::runtime_error` while the app has no window.
    [[nodiscard]] static std::string getWindowDisplayId();
};

} // namespace haylen::platform::sdl
