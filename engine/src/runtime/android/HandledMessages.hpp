#pragma once

#include <condition_variable>
#include <cstdint>
#include <mutex>

namespace haylen::platform::android {

// Tells the threads that hand messages to the frame thread of Android which of them the frame thread handled. The frame thread takes the sequence of every message it pops and then marks every message it took as handled, so a pass that took nothing never lowers what earlier passes handled, and a thread that waits for a message wakes once that message and every message before it were handled. It compiles on every platform, so the tests of every host check it.
class HandledMessages final {
  public:
    // Records on the frame thread that it took the message of the sequence.
    void take(std::uint64_t sequence) noexcept {
        taken = sequence;
    }

    // Marks on the frame thread every message it took as handled and wakes the threads that wait for them.
    void markHandled();
    void waitHandled(std::uint64_t sequence);

  private:
    std::mutex mutex;
    std::condition_variable handledChanged;
    std::uint64_t taken = 0;
    std::uint64_t handled = 0;
};

} // namespace haylen::platform::android
