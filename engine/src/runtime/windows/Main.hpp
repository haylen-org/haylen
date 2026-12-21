#pragma once

namespace haylen::platform::windows {

// Starts a Windows process, which runs in the windows subsystem, so a failure before the window opens reaches the person in a message box.
class Main final {
  public:
    [[nodiscard]] static int run(int argc, char* argv[]);

  private:
    static void prepare();
};

} // namespace haylen::platform::windows
