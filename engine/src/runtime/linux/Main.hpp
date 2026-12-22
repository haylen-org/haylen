#pragma once

#include <cstdint>

#include "runtime/sdl/OutputWindows.hpp"

namespace haylen::platform::linux {

class Accessibility;

// Starts a Linux process, whose failure before the window opens reaches the standard error.
class Main final {
  public:
    [[nodiscard]] static int run(int argc, char* argv[]);

  private:
    // The window of an output holds the native views and the elements of the GUIs on the output while it lives, and the views end before it goes.
    static void followOutputWindow(Accessibility& accessibility, std::uint32_t output, const sdl::OutputWindows::Followed& window);
    static void releaseOutputWindow(Accessibility& accessibility, std::uint32_t output);
};

} // namespace haylen::platform::linux
