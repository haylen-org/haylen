#pragma once

namespace haylen::platform::apple {

// Starts the process of an Apple app, whose main function calls `haylen_main` after it added its native handlers.
class Main final {
  public:
    [[nodiscard]] static int run(int argc, char** argv);
};

} // namespace haylen::platform::apple
