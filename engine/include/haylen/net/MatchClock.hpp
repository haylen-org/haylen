#pragma once

#include <cstddef>
#include <cstdint>
#include <vector>

namespace haylen::net {

// The clock of a match, which numbers the fixed steps of the simulation of the network apart from the frames. The authority of the match, such as its server or the host of a match between peers, advances its clock with the time of each frame and runs the steps that it answers. Every other player answers the pings of the authority into `addSample`, so its clock agrees on the number of the step, runs slightly faster or slower to stay there without a jump, and tells the delay of the input of the player, which adapts to the latency within the bounds that the app sets.
class MatchClock final {
  public:
    struct Options {
        // The steps that the simulation runs in one second.
        double stepRate = 60.0;
        // The steps that one call of `advance` runs at most, so a long frame drops the time beyond them instead of making the next frames longer.
        std::uint32_t maxSteps = 8;
        // The share by which a clock that follows the authority runs faster or slower at most, from 0 up to below 1.
        double maxSpeedChange = 0.05;
        // The seconds in which a clock that follows the authority closes the gap to its step, while the speed stays within its bounds.
        double settleTime = 1.0;
        // The seconds that a clock that follows the authority may be off before it moves to the step of the authority at once.
        double maxDrift = 1.0;
        // The steps that a clock that follows the authority runs ahead of the authority, such as the steps that a client predicts.
        double lead = 0.0;
        // The bounds of the steps by which the input of the player waits before the simulation applies it. Equal bounds keep the delay fixed.
        std::uint32_t minInputDelay = 0;
        std::uint32_t maxInputDelay = 8;
        // The latest samples that the estimates of the clock read.
        std::uint32_t samples = 16;
    };

    static constexpr double kMaxStepRate = 1000.0;

    // The largest step that a double counts exactly, so the step of another machine always becomes a step of this one.
    static constexpr double kMaxStep = 9007199254740991.0;
    static constexpr std::uint32_t kMaxSteps = 240;
    static constexpr std::uint32_t kMaxSamples = 256;

    // Makes a clock with the options of every default.
    MatchClock();

    // Throws `std::invalid_argument` for options out of their ranges.
    explicit MatchClock(const Options& options);

    // Moves the clock by the seconds of a frame and answers the steps that the simulation runs now, which a clock that just moved to the step of the authority answers as 0. Throws `std::invalid_argument` for a time that is negative or not finite.
    std::uint32_t advance(double seconds);

    // Adds the answer of the authority to a ping, which the player sent at `sentTime` of its own clock, and in which the authority answered its precise step. The first sample moves the clock to the step of the authority. Throws `std::invalid_argument` for a ping sent before 0 or after the time of the clock, and for a step that is negative or not finite.
    void addSample(double sentTime, double authorityStep);

    // The seconds that the clock advanced.
    [[nodiscard]] double getTime() const noexcept {
        return time;
    }

    // The steps that the simulation ran.
    [[nodiscard]] std::uint64_t getStep() const noexcept {
        return step;
    }

    // How far the clock is between the last step and the next one, from 0 up to below 1, which a view interpolates by.
    [[nodiscard]] double getAlpha() const noexcept {
        return alpha;
    }

    // The step with the share of the next one, which the authority answers a ping with.
    [[nodiscard]] double getPreciseStep() const noexcept {
        return static_cast<double>(step) + alpha;
    }

    // How fast the clock runs against real time, which is 1 for the authority.
    [[nodiscard]] double getSpeed() const noexcept {
        return speed;
    }

    // Whether a sample of the authority arrived, so the clock follows it.
    [[nodiscard]] bool isSynced() const noexcept {
        return !window.empty();
    }

    // The mean of the round trips of the samples, in seconds.
    [[nodiscard]] double getRoundTrip() const noexcept {
        return roundTrip;
    }

    // The mean distance of the round trips from their mean, in seconds.
    [[nodiscard]] double getJitter() const noexcept {
        return jitter;
    }

    // The steps by which the input of the player waits: half the round trip and twice the jitter, in steps and within the bounds of the options, or the lower bound before the first sample.
    [[nodiscard]] std::uint32_t getInputDelay() const noexcept;

    // The step that the input of the player gathered now belongs to.
    [[nodiscard]] std::uint64_t getInputStep() const noexcept {
        return step + getInputDelay();
    }

    // The times that the clock moved to the step of the authority at once, the first sample among them.
    [[nodiscard]] std::uint32_t getResyncCount() const noexcept {
        return resyncs;
    }

    [[nodiscard]] double getStepRate() const noexcept {
        return settings.stepRate;
    }

  private:
    struct Sample {
        double roundTrip = 0.0;
        double offset = 0.0;
    };

    static void validate(const Options& options);

    [[nodiscard]] double getTarget() const noexcept;
    void resync() noexcept;
    void estimate() noexcept;

    Options settings;
    std::vector<Sample> window;
    std::size_t nextSample = 0;
    double time = 0.0;
    std::uint64_t step = 0;
    double alpha = 0.0;
    double speed = 1.0;
    double offset = 0.0;
    double roundTrip = 0.0;
    double jitter = 0.0;
    std::uint32_t resyncs = 0;
};

} // namespace haylen::net
