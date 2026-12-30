#pragma once

#include <algorithm>
#include <cstdint>
#include <optional>

#include "haylen/core/ProcessMode.hpp"

namespace haylen::core {

// Converts variable frame durations into scaled frame time and fixed simulation steps, and holds the pause state that decides which process modes run. Pausing does not change the frame times, but no fixed steps accumulate while paused.
// The time of a frame often lasts exactly one fixed step, or a share of it such as a half, so some frames end right on the edge of a step, where a microsecond more or less would decide whether the step runs in this frame or in the next one and the steps would come as 0 and 2 in turns. Within `kEdgeShare` of an edge the clock therefore goes on as it did when it came there: a step that ran on time keeps running up to that much early, and one that waited for the next frame keeps waiting up to that much late. The steps never lead or trail the time by more than that, so their number over any time stays right.
// A frame runs at most `maxFixedSteps` fixed steps. When it owes more, because a frame took long or the steps cost more than the time they simulate, the clock drops the time beyond them, and the scaled time of the frame shrinks with it, so the whole game slows down instead of the frames growing longer and longer.
class FrameClock final {
  public:
    // The steps of a frame when nothing else is set, and the most that a frame can take.
    static constexpr std::uint32_t kDefaultMaxFixedSteps = 8;
    static constexpr std::uint32_t kMaxFixedSteps = 240;

    explicit FrameClock(double fixedStepSeconds = 1.0 / 60.0, double maxFrameSeconds = 0.25, std::uint32_t maxFixedSteps = kDefaultMaxFixedSteps) noexcept;

    // Starts a frame that lasts the seconds, in an app that asks for the frames per second, or for every refresh of the display without them. A frame that the app itself asks to last longer than `maxFrameSeconds`, or longer than `maxFixedSteps` steps, keeps its whole time, so an app of 3 frames per second runs at its usual speed.
    void advance(double frameSeconds, std::optional<int> framesPerSecond = std::nullopt) noexcept;
    [[nodiscard]] bool consumeFixedStep() noexcept;

    // Treats the next frame as taking no time, so a resume after the app was halted does not jump timers, tweens and physics forward.
    void skipNextDelta() noexcept {
        skipNext = true;
    }

    // Takes the time of the current frame back out of the fixed steps, for a frame that updates nothing, such as a frame of an app that redraws on change in which nothing changed, so the frame that updates after it owes no steps for the frames it skipped.
    void skipFixedSteps() noexcept;

    // Negative scales count as zero. Throws std::invalid_argument for a scale that is not finite.
    void setTimeScale(double value);
    [[nodiscard]] double getTimeScale() const noexcept {
        return timeScale;
    }

    void setPaused(bool value) noexcept {
        paused = value;
    }
    [[nodiscard]] bool isPaused() const noexcept {
        return paused;
    }

    // Returns whether something with the mode runs in the current pause state. The mode `Inherit` counts as `Pausable`, so callers resolve it against the parent first.
    [[nodiscard]] bool canProcess(ProcessMode mode) const noexcept {
        return canProcess(mode, paused);
    }
    [[nodiscard]] static bool canProcess(ProcessMode mode, bool gamePaused) noexcept;

    [[nodiscard]] double getDelta() const noexcept {
        return delta;
    }
    [[nodiscard]] double getUnscaledDelta() const noexcept {
        return unscaledDelta;
    }
    [[nodiscard]] double getFixedStep() const noexcept {
        return fixedStep;
    }
    [[nodiscard]] double getElapsed() const noexcept {
        return elapsed;
    }
    [[nodiscard]] std::uint64_t getFrameIndex() const noexcept {
        return frameIndex;
    }

    // The refresh of the display that the current frame belongs to, in nanoseconds of the clock of `platform::Event::time`, or 0 where the platform does not tell it. The input that waited for the frame lies before and after it, and the time in which the frame happens to start says nothing about it.
    [[nodiscard]] std::uint64_t getRefreshTime() const noexcept {
        return refreshTime;
    }

    // Tells the refresh of the next frame before it plays.
    void setRefreshTime(std::uint64_t value) noexcept {
        refreshTime = value;
    }

    // Counts the fixed steps consumed since the frame began.
    [[nodiscard]] std::uint32_t getFixedStepCount() const noexcept {
        return fixedSteps;
    }

    // Counts the fixed steps that the frame still runs, after the one that runs now.
    [[nodiscard]] std::uint32_t getOwedFixedSteps() const noexcept {
        return owedSteps;
    }

    [[nodiscard]] std::uint32_t getMaxFixedSteps() const noexcept {
        return maxSteps;
    }

    // The scaled seconds that the current frame dropped because it owed more than `getMaxFixedSteps` fixed steps, which is 0 in a frame that kept up.
    [[nodiscard]] double getDroppedTime() const noexcept {
        return dropped;
    }

    // Returns how far the frame is between the last two fixed steps, from 0 to 1.
    [[nodiscard]] double getInterpolation() const noexcept {
        return std::clamp(accumulator / fixedStep, 0.0, 1.0);
    }

  private:
    // How close to the edge of a step a frame goes on as the frames before, as a share of a step, and how close to it the clock learns whether that step runs on time. The first covers the noise in the times of a display and stays under a thousandth of a second at 60 steps per second, and the second stays under the distance between two frames of a display of 144 refreshes, 1/12 of such a step, so each step learns from its own frames.
    static constexpr double kEdgeShare = 0.03;
    static constexpr double kNearShare = 0.05;

    [[nodiscard]] std::uint32_t countOwedSteps() noexcept;

    double fixedStep;
    double maxFrameTime;
    std::uint32_t maxSteps;
    double timeScale = 1.0;
    double delta = 0.0;
    double unscaledDelta = 0.0;
    double accumulator = 0.0;
    double accumulated = 0.0;
    double dropped = 0.0;
    double elapsed = 0.0;
    std::uint64_t frameIndex = 0;
    std::uint64_t refreshTime = 0;
    std::uint32_t fixedSteps = 0;
    std::uint32_t owedSteps = 0;
    // Whether a step whose edge the frame ends on runs in this frame.
    bool runsAtEdge = true;
    bool paused = false;
    bool skipNext = false;
};

} // namespace haylen::core
