#pragma once

#include <cstdint>

namespace haylen::platform {

// Measures the seconds between frames and evens them out, so the frames that the display paces evenly advance the app evenly although the system wakes the frame thread early or late. It takes the time of the refresh that shows each frame where the platform tells it, and the time that the frame started everywhere else.
// Smoothed frames that last nearly a whole number of refreshes of the display last exactly that many, so an app whose fixed step is the refresh of its display runs one step in every frame. What the frames then miss of the real time comes back a little in each frame, so the clock of the app follows the real one on a display that refreshes faster or slower than it says.
// Once the frames kept one pace for `kSteadyFrames`, a frame that starts several milliseconds late still counts as the refreshes that the display showed, and the frame after it, which starts as much sooner, takes the rest. A refresh that the app missed is a whole one more, so it always counts. Frames whose lateness does not come back within `kLateFrames` frames have no pace of a display, such as those of an app without vsync or of a display with a variable refresh, and each lasts as long as it took until they keep a pace again.
// It limits no frame, however long it took, since the frame clock of the app does.
class FrameTimer final {
  public:
    // Returns the evened seconds since the last call, for the frame of the time in nanoseconds on a display of that many refreshes per second, or 0 where the platform does not tell them.
    [[nodiscard]] double next(std::uint64_t nanoseconds, double refreshRate) noexcept;

  private:
    static constexpr double kMinSeconds = 0.000001;
    // How far from the average a frame may last to join it, while the frames look for a pace and once they keep one, and never more than half of the average, so a missed refresh of a fast display stays out of it.
    static constexpr double kEvenSeconds = 0.002;
    static constexpr double kPacedSeconds = 0.004;
    static constexpr std::uint32_t kSteadyFrames = 8;
    // The frames that the average holds at most, which is the plain average of the frames of the pace until then, so an uneven first frame soon counts little.
    static constexpr std::uint32_t kAveragedFrames = 40;
    static constexpr std::uint32_t kLateFrames = 2;
    // The share of a refresh that may be missing for a frame to count it, since a frame thread wakes late far more often than early.
    static constexpr double kEarlyShare = 0.25;
    // How far from a whole number of refreshes a smoothed frame may last to take it, as a share of a refresh, and the most that a frame gives back of the real time, as a share of itself. Both are one value, so once the average is whole the frames give back at least what the refreshes took.
    static constexpr double kShare = 0.01;
    // The time that the frames may miss, which is more than the uneven wakes of the frame thread add up to.
    static constexpr double kMissedSeconds = 0.002;

    [[nodiscard]] double smooth(double seconds, double refreshRate) noexcept;
    [[nodiscard]] double countRefreshes(double seconds, double before, double refreshRate) noexcept;
    [[nodiscard]] double getTolerance() const noexcept;
    [[nodiscard]] double getPace(double refreshRate) const noexcept;

    std::uint64_t last = 0;
    double lastSeconds = 0.0;
    double average = 1.0 / 60.0;
    double missed = 0.0;
    std::uint32_t steadyFrames = 1;
    std::uint32_t lateFrames = 0;
};

} // namespace haylen::platform
