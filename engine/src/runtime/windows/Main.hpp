#pragma once

#include <cstdint>

#include "runtime/sdl/OutputWindows.hpp"

namespace haylen::platform::windows {

// Starts a Windows process, which runs in the windows subsystem, so a failure before the window opens reaches the person in a message box.
class Main final {
  public:
    [[nodiscard]] static int run(int argc, char* argv[]);

  private:
    static void prepare();
    static void followOutputWindow(std::uint32_t output, const sdl::OutputWindows::Followed& window);
    static void releaseOutputWindow(std::uint32_t output);
};

} // namespace haylen::platform::windows
