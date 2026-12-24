#pragma once

#include <functional>
#include <thread>
#include <vector>

namespace native_test_plugin {

// The threads of the engine part, which end before the engine stopped it. A page runs no threads besides the one of its frames, so the part there does the same work on that thread at once.
class NativeTestWorkers final {
  public:
    // Tells whether the work runs on threads besides the one of the frames.
    [[nodiscard]] static bool hasThreads();

    void run(std::function<void()> work);

    // Waits for the work that still runs.
    void end();

  private:
    std::vector<std::jthread> threads;
};

} // namespace native_test_plugin
