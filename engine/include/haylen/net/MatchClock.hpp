#pragma once

#include <cstddef>
#include <cstdint>
#include <vector>

namespace haylen::net {

// The clock of a match, which numbers the fixed steps of the simulation of the network apart from the frames. The authority of the match, such as its server or the host of a match between peers, advances its clock with the time of each frame and runs the steps that it answers. Every other player answers the pings of the authority into `addSample`, so its clock agrees on the number of the step, runs slightly faster or slower to stay there without a jump, and tells the delay of the input of the player and the step of the state that the player shows, which both adapt to the latency within the bounds that the app sets. An authority that also tells how early the commands of a player arrive, which the player hands to `addArrival`, makes the delay cover the frames of a slow machine too.
class MatchClock final {
  public:
    struct Options {
        // The steps that the simulation runs in one second.
        double stepRate = 60.0;
        // The steps that one call of `advance` runs at most, so a long frame drops the time beyond them instead of making the next frames longer.
        std::uint32_t maxSteps = 8;
        // The share by which a clock that follows the authority runs faster or slower to close a small gap, which nobody sees, from 0 up to below 1. A gap that it would not close within two seconds, such as after a server that stood still, takes a larger share, up to half the speed, so it closes in about those two seconds. The value 0 keeps the speed whatever the gap is.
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
        // The steps that one late command adds to the delay of the input at most, or 0 to keep the delay to what the samples tell.
        std::uint32_t maxInputRise = 4;
        // The seconds without a late command after which the delay of the input starts to give back the steps that late commands added.
        double calmTime = 5.0;
        // The steps by which a player shows the state behind what the network takes: the next state to interpolate to, the steps between two packets and the frame in which one arrives.
        double viewMargin = 3.0;
        // The bounds of the steps by which a player shows the state behind the authority. Equal bounds keep the delay fixed.
        double minViewDelay = 0.0;
        double maxViewDelay = 30.0;
        // The latest samples that the estimates of the clock read. The clock follows the sample of the shortest round trip, until none of the latest eighth of the samples agrees with it any more, as after a server that fell behind dropped steps.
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

    // Adds the answer of the authority to a ping, which the player sent at `sentTime` of its own clock, and in which the authority answered its precise step. The first sample moves the clock to the step of the authority. Throws `std::invalid_argument` for a ping sent before 0 or after the time of the clock, and for a step that is negative, not finite or above `kMaxStep`.
    void addSample(double sentTime, double authorityStep);

    // Adds how early a command of the player reached the authority, as the authority tells it: the steps that it still had to run before the step of the command, 0 for a command that came just in time and below 0 for one whose step ran without it. A late command raises the delay of the input at once, and further late ones count again only once a command with the raised delay can have arrived. The clock ignores it before the first sample.
    void addArrival(std::int64_t margin) noexcept;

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

    // The mean of the round trips of the samples, in seconds, without those that took far longer than the middle one, such as the answers of an authority that stood still.
    [[nodiscard]] double getRoundTrip() const noexcept {
        return roundTrip;
    }

    // The mean distance of those round trips from their mean, in seconds.
    [[nodiscard]] double getJitter() const noexcept {
        return jitter;
    }

    // The steps by which the input of the player waits: half the round trip and twice the jitter, in steps, with the steps that late commands added, all within the bounds of the options, or the lower bound before the first sample.
    [[nodiscard]] std::uint32_t getInputDelay() const noexcept;

    // The steps of the delay of the input that late commands added.
    [[nodiscard]] std::uint32_t getInputRise() const noexcept {
        return inputRise;
    }

    // The step that the input of the player gathered now belongs to. A clock that follows the authority counts it from the step of the authority, so a clock that dropped steps in a long frame and closes that gap by its speed still names a step that the authority has not run. A better sample may take it a step back, so a player gives its input only to the steps after the last one that it gave it to.
    [[nodiscard]] std::uint64_t getInputStep() const noexcept;

    // The step of the state that the player shows now, which lies so far behind the authority that the state of it and the one after it arrived already: half the round trip, twice the jitter and the margin. It never goes back while the clock keeps its count of `getResyncCount`.
    [[nodiscard]] double getViewStep() const noexcept {
        return viewStep;
    }

    // The steps by which the shown state lies behind the authority, which change so slowly that nobody sees the time run at another speed.
    [[nodiscard]] double getViewDelay() const noexcept {
        return viewDelay;
    }

    // The times that the clock moved to the step of the authority at once, the first sample among them.
    [[nodiscard]] std::uint32_t getResyncCount() const noexcept {
        return resyncCount;
    }

    [[nodiscard]] double getStepRate() const noexcept {
        return settings.stepRate;
    }

  private:
    struct Sample {
        double roundTrip = 0.0;
        double offset = 0.0;
    };

    // A round trip beyond this many times the middle one and this many seconds more is a pause of the authority and no property of the network.
    static constexpr double kPauseShare = 2.0;
    static constexpr double kPauseTime = 0.05;

    // The shortest time that a raised delay takes to show in the commands that arrive, which holds on a network without latency.
    static constexpr double kShortestAnswer = 0.1;

    // The time between two steps that the delay gives back once the calm time passed, a change of the speed of the player that nobody sees.
    static constexpr double kReturnTime = 0.5;

    // The share of real time by which the delay of the view grows or shrinks.
    static constexpr double kViewChange = 0.1;

    // The latest samples, one of so many of the window, decide whether an older one still holds.
    static constexpr std::uint32_t kLatestShare = 8;

    // The seconds in which a clock closes a gap that its small change of speed would close later, and the largest share of its speed that this takes.
    static constexpr double kRecoveryTime = 2.0;
    static constexpr double kMostRecovery = 0.5;

    // The smallest margin of that time that lets one more step go. It is 2, so the commands still arrive with a step to spare once the step is gone.
    static constexpr std::int64_t kReturnMargin = 2;

    static void validate(const Options& options);

    [[nodiscard]] double getTarget() const noexcept;

    // The share by which the speed changes now to close the gap in steps.
    [[nodiscard]] double closeGap(double gap) noexcept;
    [[nodiscard]] std::uint32_t getSampledDelay() const noexcept;
    [[nodiscard]] double getAnswerTime() const noexcept;
    void giveBack(std::int64_t margin) noexcept;
    void startCalm() noexcept;
    void resync() noexcept;
    [[nodiscard]] double getNeededViewDelay() const noexcept;
    void advanceView(double seconds) noexcept;
    [[nodiscard]] bool agree(const Sample& first, const Sample& second) const noexcept;
    [[nodiscard]] bool isCurrent(const Sample& sample) const noexcept;
    [[nodiscard]] double getLongestTrip() noexcept;
    void estimate() noexcept;

    Options settings;
    std::vector<Sample> window;

    // The round trips of the window while the clock looks for the middle one, in memory that it keeps.
    std::vector<double> trips;
    std::size_t nextSample = 0;
    double time = 0.0;
    std::uint64_t step = 0;
    double alpha = 0.0;
    double recovery = 0.0;
    double speed = 1.0;
    double offset = 0.0;
    double roundTrip = 0.0;
    double jitter = 0.0;
    std::uint32_t resyncCount = 0;
    std::uint32_t inputRise = 0;
    double nextRise = 0.0;
    double calmSince = 0.0;
    double viewDelay = 0.0;
    double viewStep = 0.0;
    std::int64_t leastMargin = 0;
    bool returning = false;
};

} // namespace haylen::net
