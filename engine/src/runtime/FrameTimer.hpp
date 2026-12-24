#pragma once

#include <cstdint>

namespace haylen::platform {

// Measures the seconds between frames and smooths them, so the frames that the display paces evenly advance the app evenly although the system wakes the frame thread a little early or late. A frame that takes clearly longer or shorter than the ones before starts the smoothing again from its own duration.
// Smoothed frames that last nearly a whole number of refreshes of the display last exactly that many, so an app whose fixed step is the refresh of its display runs one step in every frame. What the frames then miss of the real time comes back a little in each frame, so the clock of the app follows the real one on a display that refreshes faster or slower than it says.
class FrameTimer final {
  public:
    // Returns the smoothed seconds since the last call, for the frame that starts at the time in nanoseconds on a display of that many refreshes per second, or 0 where the platform does not tell them.
    [[nodiscard]] double next(std::uint64_t nanoseconds, double refreshRate) noexcept;

  private:
    static constexpr double kMinSeconds = 0.000001;
    static constexpr double kMaxSeconds = 0.1;
    static constexpr double kResetSeconds = 0.004;
    static constexpr double kSmoothing = 0.025;
    // How far from a whole number of refreshes a smoothed frame may last to take it, as a share of a refresh, and the most that a frame gives back of the real time, as a share of itself. Both are one value, so the frames always give back at least what the refreshes took.
    static constexpr double kShare = 0.01;
    // The time that the frames may miss, which is more than the uneven wakes of the frame thread add up to.
    static constexpr double kMissedSeconds = 0.002;

    [[nodiscard]] static double toRefreshes(double seconds, double refreshRate) noexcept;

    std::uint64_t last = 0;
    double average = 1.0 / 60.0;
    double missed = 0.0;
};

} // namespace haylen::platform
