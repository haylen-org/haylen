#pragma once

namespace haylen::platform {

// Starts a Linux process, whose failure before the window opens reaches the standard error.
class LinuxMain final {
  public:
    [[nodiscard]] static int run(int argc, char* argv[]);
};

} // namespace haylen::platform
