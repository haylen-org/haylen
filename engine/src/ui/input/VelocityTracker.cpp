#include "haylen/ui/input/VelocityTracker.hpp"

#include <algorithm>
#include <cmath>

namespace haylen::ui {

void VelocityTracker::add(double seconds, math::Vec2 position) noexcept {
    samples[next] = {.seconds = seconds, .position = position};
    next = (next + 1) % kMaxSamples;
    stored = stored < kMaxSamples ? stored + 1 : kMaxSamples;
}

void VelocityTracker::clear() noexcept {
    next = 0;
    stored = 0;
}

math::Vec2 VelocityTracker::findDragOffset(double refresh) const noexcept {
    if (refresh <= 0.0 || stored < 2) {
        return {};
    }

    // The two samples around the moment, or the last two for a moment after the newest one.
    const double wanted = refresh - kResampleLatency;
    std::size_t age = 1;
    while (age + 1 < stored && getRecent(age).seconds > wanted) {
        ++age;
    }

    const Sample& newest = getRecent(0);
    const Sample& older = getRecent(age);
    const Sample& newer = getRecent(age - 1);
    const double gap = newer.seconds - older.seconds;

    // The screen reads a moving finger again within the longest of its last gaps.
    double due = 0.0;
    for (std::size_t index = 1; index < std::min(stored, kResampleGaps + 1); ++index) {
        due = std::max(due, getRecent(index - 1).seconds - getRecent(index).seconds);
    }

    if (gap < kResampleLeastGap || gap > kResampleMostGap || wanted > newest.seconds + due) {
        return {};
    }

    const double latest = newest.seconds + std::min(gap * 0.5, kResampleMostAhead);
    const double share = (std::clamp(wanted, older.seconds, latest) - older.seconds) / gap;
    return older.position + (newer.position - older.position) * static_cast<float>(share) - newest.position;
}

std::size_t VelocityTracker::countMotion() const noexcept {
    if (stored == 0) {
        return 0;
    }

    const double newest = getRecent(0).seconds;
    std::size_t count = 1;
    while (count < stored) {
        const Sample& older = getRecent(count);
        const bool paused = getRecent(count - 1).seconds - older.seconds > kPause;
        if (paused || newest - older.seconds > kHorizon) {
            break;
        }

        ++count;
    }

    return count;
}

math::Vec2 VelocityTracker::getVelocity() const noexcept {
    const std::size_t count = countMotion();
    if (count < 2) {
        return {};
    }

    return {getSpeed(count, true), getSpeed(count, false)};
}

math::Vec2 VelocityTracker::getVelocity(double seconds) const noexcept {
    return hasRested(seconds) ? math::Vec2{} : getVelocity();
}

math::Vec2 VelocityTracker::getSettledVelocity(double seconds) const noexcept {
    if (hasRested(seconds)) {
        return {};
    }

    const std::size_t count = countMotion();
    const double end = getRecent(0).seconds - kSettledTail;
    const double start = std::max(end - kSettledSpan, getRecent(count - 1).seconds);
    if (end - start < kSettledTail) {
        return getVelocity();
    }

    return (getPosition(end, count) - getPosition(start, count)) / static_cast<float>(end - start);
}

bool VelocityTracker::hasRested(double seconds) const noexcept {
    return stored == 0 || seconds - getRecent(0).seconds > kPause;
}

math::Vec2 VelocityTracker::getPosition(double seconds, std::size_t count) const noexcept {
    std::size_t age = 1;
    while (age + 1 < count && getRecent(age).seconds > seconds) {
        ++age;
    }

    const Sample& older = getRecent(age);
    const Sample& newer = getRecent(age - 1);
    const double gap = newer.seconds - older.seconds;
    const double share = gap > 0.0 ? (seconds - older.seconds) / gap : 1.0;
    return older.position + (newer.position - older.position) * static_cast<float>(share);
}

float VelocityTracker::getSpeed(std::size_t count, bool horizontal) const noexcept {
    const double slope = fit(count, horizontal);
    for (std::size_t age = 1; age < count; ++age) {
        const math::Vec2 step = getRecent(age - 1).position - getRecent(age).position;
        if (const float moved = horizontal ? step.x : step.y; moved != 0.0F) {
            return (slope > 0.0) == (moved > 0.0F) ? static_cast<float>(slope) : 0.0F;
        }
    }

    return 0.0F;
}

// The sums of the normal equations take the times from the newest sample, so the slope at the newest sample is the coefficient of the first degree.
double VelocityTracker::fit(std::size_t count, bool horizontal) const noexcept {
    const double newest = getRecent(0).seconds;
    double t1 = 0.0;
    double t2 = 0.0;
    double t3 = 0.0;
    double t4 = 0.0;
    double y0 = 0.0;
    double y1 = 0.0;
    double y2 = 0.0;
    for (std::size_t age = 0; age < count; ++age) {
        const Sample& sample = getRecent(age);
        const double t = sample.seconds - newest;
        const auto y = static_cast<double>(horizontal ? sample.position.x : sample.position.y);
        t1 += t;
        t2 += t * t;
        t3 += t * t * t;
        t4 += t * t * t * t;
        y0 += y;
        y1 += t * y;
        y2 += t * t * y;
    }

    const auto n = static_cast<double>(count);
    const double determinant = n * (t2 * t4 - t3 * t3) - t1 * (t1 * t4 - t3 * t2) + t2 * (t1 * t3 - t2 * t2);
    const double scale = n * t4;
    if (count >= 3 && std::fabs(determinant) > scale * t2 * 1.0e-9) {
        return (n * (y1 * t4 - t3 * y2) - y0 * (t1 * t4 - t3 * t2) + t2 * (t1 * y2 - y1 * t2)) / determinant;
    }

    const double line = n * t2 - t1 * t1;
    return line > 0.0 ? (n * y1 - t1 * y0) / line : 0.0;
}

const VelocityTracker::Sample& VelocityTracker::getRecent(std::size_t age) const noexcept {
    return samples[(next + kMaxSamples - 1 - age) % kMaxSamples];
}

} // namespace haylen::ui
