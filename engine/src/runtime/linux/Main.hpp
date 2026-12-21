#pragma once

namespace haylen::platform::linux {

// Starts a Linux process, whose failure before the window opens reaches the standard error.
class Main final {
  public:
    [[nodiscard]] static int run(int argc, char* argv[]);
};

} // namespace haylen::platform::linux
