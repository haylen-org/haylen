#include "runtime/FrameTimer.hpp"

#include <algorithm>
#include <cmath>

namespace haylen::platform {

double FrameTimer::next(std::uint64_t nanoseconds, double refreshRate) noexcept {
    if (last == 0) {
        last = nanoseconds;
        return average;
    }

    const double seconds = std::clamp(static_cast<double>(nanoseconds - last) / 1e9, kMinSeconds, kMaxSeconds);
    last = nanoseconds;

    if (std::abs(seconds - average) > kResetSeconds) {
        average = seconds;
        missed = 0.0;
    } else {
        average += kSmoothing * (seconds - average);
    }

    double frame = toRefreshes(average, refreshRate);
    missed += seconds - frame;
    if (std::abs(missed) > kMissedSeconds) {
        const double given = std::clamp(missed, -frame * kShare, frame * kShare);
        frame += given;
        missed -= given;
    }

    return frame;
}

double FrameTimer::toRefreshes(double seconds, double refreshRate) noexcept {
    if (refreshRate <= 0.0) {
        return seconds;
    }

    const double refresh = 1.0 / refreshRate;
    const double whole = std::max(1.0, std::round(seconds * refreshRate)) * refresh;
    return std::abs(seconds - whole) <= refresh * kShare ? whole : seconds;
}

} // namespace haylen::platform
