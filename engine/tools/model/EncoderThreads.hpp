#pragma once

#include <functional>

namespace haylen::tools::model {

// Runs the work of an encoder of textures on every processor of the machine, since the tool encodes on the machine that builds the app and nothing else waits for it.
class EncoderThreads final {
  public:
    // The threads that an encoding runs on, at least one.
    [[nodiscard]] static unsigned getCount() noexcept;

    // Runs the work once on each of `count` threads with the index of its thread, waits for all of them and throws the first failure of a thread once every thread ended.
    static void run(unsigned count, const std::function<void(unsigned index)>& work);

    // Runs the work for each item, one after another on each of at most `count` threads, as `run` does.
    static void runEach(unsigned count, int items, const std::function<void(int item)>& work);
};

} // namespace haylen::tools::model
