#include "runtime/FrameTimer.hpp"

#include <algorithm>
#include <cmath>
#include <utility>

namespace haylen::platform {

double FrameTimer::next(std::uint64_t nanoseconds, double refreshRate) noexcept {
    if (last == 0) {
        last = nanoseconds;
        return average;
    }

    const double seconds = nanoseconds > last ? static_cast<double>(nanoseconds - last) / 1e9 : kMinSeconds;
    last = nanoseconds;
    const double before = std::exchange(lastSeconds, seconds);

    if (lateFrames == 0 && std::abs(seconds - average) <= getTolerance()) {
        return smooth(seconds, refreshRate);
    }

    return countRefreshes(seconds, before, refreshRate);
}

// The average only counts how long the frames last. The missed time keeps what it takes from them, which the frames give back little by little.
double FrameTimer::smooth(double seconds, double refreshRate) noexcept {
    steadyFrames = std::min(steadyFrames + 1, kAveragedFrames);
    average += (seconds - average) / steadyFrames;

    double frame = getPace(refreshRate);
    missed += seconds - frame;
    if (std::abs(missed) > kMissedSeconds) {
        const double given = std::clamp(missed, -frame * kShare, frame * kShare);
        frame += given;
        missed -= given;
    }

    return frame;
}

// Counts the refreshes of a frame that lasted clearly longer or shorter than the average. A late frame is followed by a short one, so two frames in a row that last alike without fitting the pace are a new pace.
double FrameTimer::countRefreshes(double seconds, double before, double refreshRate) noexcept {
    const double owed = seconds + missed;
    const bool alike = lateFrames > 0 && std::abs(seconds - before) <= kEvenSeconds;

    if (steadyFrames >= kSteadyFrames && !alike) {
        const double refresh = getPace(refreshRate);
        const double refreshes = std::floor((owed / refresh) + kEarlyShare);
        const double rest = owed - (refreshes * refresh);
        const bool even = std::abs(rest) <= getTolerance();
        if (refreshes > 0.0 && (even || lateFrames < kLateFrames)) {
            lateFrames = even ? 0 : lateFrames + 1;
            missed = rest;
            return refreshes * refresh;
        }
    }

    average = seconds;
    steadyFrames = 1;
    lateFrames = 0;
    const double frame = std::max(owed, kMinSeconds);
    missed = owed - frame;
    return frame;
}

double FrameTimer::getTolerance() const noexcept {
    return std::min(steadyFrames >= kSteadyFrames ? kPacedSeconds : kEvenSeconds, average * 0.5);
}

// An average of few frames is less certain, so it may lie further from the refreshes that it means.
double FrameTimer::getPace(double refreshRate) const noexcept {
    if (refreshRate <= 0.0) {
        return average;
    }

    const double refresh = 1.0 / refreshRate;
    const double whole = std::max(1.0, std::round(average * refreshRate)) * refresh;
    const double farthest = refresh * kShare * kAveragedFrames / steadyFrames;
    return std::abs(average - whole) <= farthest ? whole : average;
}

} // namespace haylen::platform
