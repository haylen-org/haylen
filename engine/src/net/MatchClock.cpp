#include "haylen/net/MatchClock.hpp"

#include <algorithm>
#include <cmath>
#include <format>
#include <limits>
#include <stdexcept>

namespace haylen::net {

MatchClock::MatchClock() : MatchClock(Options{}) {}

MatchClock::MatchClock(const Options& options) : settings(options) {
    validate(options);
    window.reserve(options.samples);
}

std::uint32_t MatchClock::advance(double seconds) {
    if (!std::isfinite(seconds) || seconds < 0.0) {
        throw std::invalid_argument("A match clock advances by a finite time of 0 seconds or more.");
    }

    // The gap is measured before the time of the frame passes, so the steps of the frame never count as a gap.
    const double gap = getTarget() - getPreciseStep();
    time += seconds;
    speed = 1.0;
    if (isSynced()) {
        // A gap beyond the drift moves the clock at once, and a smaller one changes the speed in proportion to it.
        if (std::abs(gap) > settings.maxDrift * settings.stepRate) {
            resync();
            return 0;
        }

        const double change = gap / (settings.settleTime * settings.stepRate);
        speed = 1.0 + std::clamp(change, -settings.maxSpeedChange, settings.maxSpeedChange);
    }

    // The steps beyond the most of one call are dropped, so a long frame never makes the frames after it longer.
    const double owed = alpha + (seconds * settings.stepRate * speed);
    const double whole = std::floor(owed);
    const auto steps = static_cast<std::uint32_t>(std::min(whole, static_cast<double>(settings.maxSteps)));
    alpha = owed - whole;
    step += steps;
    return steps;
}

void MatchClock::addSample(double sentTime, double authorityStep) {
    if (!std::isfinite(sentTime) || sentTime < 0.0 || sentTime > time) {
        throw std::invalid_argument(std::format("A sample of a match clock answers a ping sent between 0 and the {} seconds of the clock, and {} is not.", time, sentTime));
    }

    if (!std::isfinite(authorityStep) || authorityStep < 0.0 || authorityStep > kMaxStep) {
        throw std::invalid_argument(std::format("The step that the authority of a match answers is from 0 to {:.0f}.", kMaxStep));
    }

    // The authority answered halfway through the round trip, so its step has moved by half a round trip since then.
    const double trip = time - sentTime;
    const Sample sample{.roundTrip = trip, .offset = authorityStep + (trip * 0.5 * settings.stepRate) - (time * settings.stepRate)};
    const bool first = window.empty();
    if (window.size() < settings.samples) {
        window.push_back(sample);
    } else {
        window[nextSample] = sample;
    }

    nextSample = (nextSample + 1) % settings.samples;
    estimate();
    if (first) {
        resync();
    }
}

void MatchClock::addArrival(std::int64_t margin) noexcept {
    if (!isSynced()) {
        return;
    }

    if (margin >= 0) {
        giveBack(margin);
        return;
    }

    returning = false;
    startCalm();
    if (time < nextRise) {
        return;
    }

    const std::int64_t most = settings.maxInputRise;
    const auto late = static_cast<std::uint32_t>(-std::max(margin, -most));
    inputRise += std::min(late, settings.maxInputDelay - getInputDelay());
    nextRise = time + getAnswerTime();
}

// The first step comes back after the calm time, so the delay does not swing on a machine that is late from time to time. The next ones follow quickly while every command keeps room for one step less, and without that room the calm time starts again.
void MatchClock::giveBack(std::int64_t margin) noexcept {
    leastMargin = std::min(leastMargin, margin);
    const double wait = returning ? std::max(kReturnTime, getAnswerTime()) : settings.calmTime;
    if (inputRise == 0 || time - calmSince < wait) {
        return;
    }

    const bool room = !returning || leastMargin >= kReturnMargin;
    if (room) {
        --inputRise;
    }

    returning = room;
    startCalm();
}

void MatchClock::startCalm() noexcept {
    calmSince = time;
    leastMargin = std::numeric_limits<std::int64_t>::max();
}

// The time that a change of the delay takes to show in the margins that the authority tells.
double MatchClock::getAnswerTime() const noexcept {
    return std::max(roundTrip * 1.5, kShortestAnswer);
}

std::uint32_t MatchClock::getInputDelay() const noexcept {
    const std::uint32_t sampled = getSampledDelay();
    return sampled + std::min(inputRise, settings.maxInputDelay - sampled);
}

std::uint64_t MatchClock::getInputStep() const noexcept {
    std::uint64_t base = step;
    if (isSynced()) {
        base = std::max(base, static_cast<std::uint64_t>(std::max(getTarget(), 0.0)));
    }

    return base + getInputDelay();
}

void MatchClock::validate(const Options& options) {
    if (!std::isfinite(options.stepRate) || options.stepRate <= 0.0 || options.stepRate > kMaxStepRate) {
        throw std::invalid_argument(std::format("A match clock runs above 0 and at most {} steps in a second.", kMaxStepRate));
    }

    if (options.maxSteps == 0 || options.maxSteps > kMaxSteps) {
        throw std::invalid_argument(std::format("A match clock runs from 1 to {} steps in one advance.", kMaxSteps));
    }

    if (!std::isfinite(options.maxSpeedChange) || options.maxSpeedChange < 0.0 || options.maxSpeedChange >= 1.0) {
        throw std::invalid_argument("A match clock changes its speed by a share from 0 up to below 1.");
    }

    if (!std::isfinite(options.settleTime) || options.settleTime <= 0.0 || !std::isfinite(options.maxDrift) || options.maxDrift <= 0.0) {
        throw std::invalid_argument("A match clock needs a time to settle and a drift of more than 0 seconds.");
    }

    if (!std::isfinite(options.lead)) {
        throw std::invalid_argument("A match clock runs ahead of its authority by a finite number of steps.");
    }

    if (options.minInputDelay > options.maxInputDelay) {
        throw std::invalid_argument("The least delay of the input of a match clock is at most its largest delay.");
    }

    if (!std::isfinite(options.calmTime) || options.calmTime <= 0.0) {
        throw std::invalid_argument("A match clock needs a calm time of more than 0 seconds.");
    }

    if (options.samples == 0 || options.samples > kMaxSamples) {
        throw std::invalid_argument(std::format("A match clock reads from 1 to {} samples.", kMaxSamples));
    }
}

// The step of the authority now, as the samples tell it, with the lead of this clock.
double MatchClock::getTarget() const noexcept {
    return (time * settings.stepRate) + offset + settings.lead;
}

std::uint32_t MatchClock::getSampledDelay() const noexcept {
    if (!isSynced()) {
        return settings.minInputDelay;
    }

    const double steps = std::ceil(((roundTrip * 0.5) + (2.0 * jitter)) * settings.stepRate);
    const double bounded = std::clamp(steps, static_cast<double>(settings.minInputDelay), static_cast<double>(settings.maxInputDelay));
    return static_cast<std::uint32_t>(bounded);
}

void MatchClock::resync() noexcept {
    const double target = std::max(getTarget(), 0.0);
    const double whole = std::floor(target);
    step = static_cast<std::uint64_t>(whole);
    alpha = target - whole;
    speed = 1.0;
    ++resyncs;
}

// The sample of the shortest round trip waited least in queues, so its offset is the most exact one.
void MatchClock::estimate() noexcept {
    const auto fastest = std::ranges::min_element(window, {}, &Sample::roundTrip);
    offset = fastest->offset;

    double total = 0.0;
    for (const Sample& sample : window) {
        total += sample.roundTrip;
    }

    const double count = static_cast<double>(window.size());
    roundTrip = total / count;
    double spread = 0.0;
    for (const Sample& sample : window) {
        spread += std::abs(sample.roundTrip - roundTrip);
    }

    jitter = spread / count;
}

} // namespace haylen::net
