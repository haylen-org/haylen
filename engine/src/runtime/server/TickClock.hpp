#pragma once

#include <chrono>
#include <cstdint>

namespace haylen::platform::server {

// The times of the ticks of a dedicated server. A tick that ends late lets the next ones run back to back until the server catches up, and a server that falls more than `kMaxBehind` behind drops the whole ticks that it missed and keeps the rest of the time to catch up.
class TickClock final {
  public:
    using Time = std::chrono::steady_clock::time_point;

    // The time that a server catches up at most, which covers the pauses that a busy machine or the timers of its system give a process now and then, since the players of a match go on by the real time and every dropped tick leaves them ahead of the server.
    static constexpr std::chrono::milliseconds kMaxBehind{250};

    struct Tick {
        bool late = false;
        std::int64_t skipped = 0;
    };

    explicit TickClock(Time start) noexcept : next(start) {}

    // Ends the tick that ran until the time, and tells whether it ended after its time and how many ticks the server drops.
    Tick end(Time ended, std::chrono::steady_clock::duration period) noexcept;

    // When the next tick runs, which lies in the past while the server catches up.
    [[nodiscard]] Time getNext() const noexcept {
        return next;
    }

  private:
    Time next;
};

} // namespace haylen::platform::server
