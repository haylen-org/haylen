#pragma once

namespace haylen::platform {

// Starts the process of an Apple app, whose main function calls `haylen_main` after registering its native handlers.
class AppleMain final {
  public:
    [[nodiscard]] static int run(int argc, char* argv[]);
};

} // namespace haylen::platform
