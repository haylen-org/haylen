#include "haylen/core/FrameClock.hpp"

#include <algorithm>
#include <cmath>
#include <stdexcept>

namespace haylen::core {

FrameClock::FrameClock(double fixedStepSeconds, double maxFrameSeconds, std::uint32_t maxFixedSteps) noexcept : fixedStep(fixedStepSeconds), maxFrameTime(maxFrameSeconds), maxSteps(maxFixedSteps) {}

// The time beyond the steps a frame may run leaves the scaled time of the frame too, so the variable updates, timers and tweens slow down with the simulation and stay in step with it.
void FrameClock::advance(double frameSeconds) noexcept {
    unscaledDelta = skipNext ? 0.0 : std::clamp(frameSeconds, 0.0, maxFrameTime);
    skipNext = false;
    delta = unscaledDelta * timeScale;
    dropped = 0.0;
    const double before = accumulator;
    if (!paused) {
        // The time that the frame keeps comes from the limit rather than from what it drops, so a huge time scale loses no precision of the steps it runs.
        const double owed = accumulator + delta;
        const double limit = fixedStep * maxSteps;
        if (owed > limit) {
            dropped = owed - limit;
            delta = std::max(0.0, limit - accumulator);
            accumulator = limit;
            runsAtEdge = true;
        } else {
            accumulator = owed;
        }
    }

    accumulated = accumulator - before;

    elapsed += delta;
    ++frameIndex;
    fixedSteps = 0;
    owedSteps = countOwedSteps();
}

// A frame that ends on neither side of the edge runs the steps that it holds, and one that comes near an edge tells on which side of it the frames are.
std::uint32_t FrameClock::countOwedSteps() noexcept {
    const double steps = accumulator / fixedStep;
    const double edge = std::round(steps);
    const double past = steps - edge;
    if (std::abs(past) <= kEdgeShare) {
        return static_cast<std::uint32_t>(std::max(0.0, runsAtEdge ? edge : edge - 1.0));
    }

    if (std::abs(past) <= kNearShare) {
        runsAtEdge = past > 0.0;
    }

    return static_cast<std::uint32_t>(std::max(0.0, std::floor(steps)));
}

bool FrameClock::consumeFixedStep() noexcept {
    if (paused || owedSteps == 0) {
        return false;
    }

    accumulator -= fixedStep;
    --owedSteps;
    ++fixedSteps;
    return true;
}

void FrameClock::skipFixedSteps() noexcept {
    accumulator -= accumulated;
    accumulated = 0.0;
    owedSteps = 0;
}

// An infinite scale would turn every scaled time into infinity or NaN.
void FrameClock::setTimeScale(double value) {
    if (!std::isfinite(value)) {
        throw std::invalid_argument("The time scale must be a finite number.");
    }

    timeScale = std::max(0.0, value);
}

bool FrameClock::canProcess(ProcessMode mode, bool gamePaused) noexcept {
    switch (mode) {
    case ProcessMode::Inherit:
    case ProcessMode::Pausable:
        return !gamePaused;
    case ProcessMode::WhenPaused:
        return gamePaused;
    case ProcessMode::Always:
        return true;
    case ProcessMode::Disabled:
        return false;
    }

    return false;
}

} // namespace haylen::core
