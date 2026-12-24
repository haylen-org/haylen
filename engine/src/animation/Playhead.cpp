#include "haylen/animation/Playhead.hpp"

#include <algorithm>
#include <bit>
#include <cmath>

namespace haylen::animation {

void Playhead::start(float clipDuration) noexcept {
    duration = clipDuration;
    phase = speed < 0.0F ? duration : 0.0F;
    elapsed = 0.0;
    wraps = 0.0;
    finished = false;
    fresh = true;
}

Playhead::State Playhead::save() const noexcept {
    return {.duration = duration, .loop = loop, .speed = speed, .finished = finished, .fresh = fresh, .phase = phase, .elapsed = elapsed};
}

void Playhead::restore(const State& state) noexcept {
    duration = state.duration;
    loop = state.loop;
    speed = state.speed;
    finished = state.finished;
    fresh = state.fresh;
    phase = state.phase;
    elapsed = state.elapsed;
    wraps = 0.0;
    passed.clear();
}

void Playhead::State::mix(core::Fnv1a<std::uint64_t>& hash) const noexcept {
    hash.mix(std::bit_cast<std::uint32_t>(duration));
    hash.mix(static_cast<std::uint64_t>(loop));
    hash.mix(std::bit_cast<std::uint32_t>(speed));
    hash.mix(finished ? 1U : 0U);
    hash.mix(fresh ? 1U : 0U);
    hash.mix(std::bit_cast<std::uint32_t>(phase));
    hash.mix(std::bit_cast<std::uint64_t>(elapsed));
}

float Playhead::getPeriod() const noexcept {
    return loop == Loop::PingPong ? duration * 2.0F : duration;
}

float Playhead::timeOfPhase(float value) const noexcept {
    return value <= duration ? value : duration * 2.0F - value;
}

float Playhead::getTime() const noexcept {
    return timeOfPhase(phase);
}

void Playhead::setTime(float value) noexcept {
    phase = value;
    elapsed = static_cast<double>(value);
    wraps = 0.0;
    finished = false;
    fresh = true;
}

void Playhead::setSpeed(float value) noexcept {
    speed = value;
    finished = finished && (value == 0.0F || phase == (value > 0.0F ? duration : 0.0F));
}

void Playhead::setLoop(Loop value) noexcept {
    if (value == loop) {
        return;
    }

    phase = getTime();
    loop = value;
    finished = finished && loop == Loop::Once;
}

bool Playhead::move(float amount, std::span<const Event> events) {
    passed.clear();
    elapsed += static_cast<double>(std::fabs(amount));
    wraps = 0.0;

    // A clip without length reports its events once, as the playhead first moves.
    if (duration == 0.0F) {
        if (!fresh) {
            return false;
        }

        collect(0.0F, 0.0F, true, events);
        fresh = false;
        const bool completes = loop == Loop::Once && !finished;
        finished = finished || completes;
        return completes;
    }

    if (amount == 0.0F) {
        return false;
    }

    if (loop == Loop::Once) {
        const float end = std::clamp(phase + amount, 0.0F, duration);
        const bool reached = amount > 0.0F ? end == duration : end == 0.0F;
        if (end == phase && (finished || !reached)) {
            return false;
        }

        collect(phase, end, fresh, events);
        phase = end;
        fresh = false;
        const bool completes = reached && !finished;
        finished = reached;
        return completes;
    }

    if (amount > 0.0F) {
        moveForward(amount, events);
    } else {
        moveBackward(amount, events);
    }

    return false;
}

// A playhead that turns at the ends reaches a time at two places of its cycle, going and coming back, and takes the nearer one.
bool Playhead::follow(float share, std::span<const Event> events) {
    const float target = share * duration;
    if (loop == Loop::Once || duration == 0.0F) {
        return move(target - phase, events);
    }

    const float period = getPeriod();
    float amount = std::remainder(target - phase, period);
    if (loop == Loop::PingPong) {
        const float back = std::remainder(period - target - phase, period);
        amount = std::fabs(back) < std::fabs(amount) ? back : amount;
    }

    return move(amount, events);
}

// A move that wraps passes the rest of the cycle, whole cycles and the start of the last one. Only the last passes report their events, and the remainder of a float division keeps the phase exact at any distance.
void Playhead::moveForward(float amount, std::span<const Event> events) {
    const float period = getPeriod();
    const float end = phase + amount;
    if (end <= period) {
        collect(phase, end, fresh, events);
        phase = end;
        fresh = false;
        return;
    }

    float last = std::fmod(end, period);
    if (last == 0.0F) {
        last = period;
    }

    const double whole = std::round((static_cast<double>(end) - last) / period) - 1.0;
    wraps = whole + 1.0;
    const bool reportsAll = whole + 2.0 <= kMaxReportedPasses;
    const int reported = reportsAll ? static_cast<int>(whole) : kMaxReportedPasses - 1;
    if (reportsAll) {
        collect(phase, period, fresh, events);
    }

    for (int pass = 0; pass < reported; ++pass) {
        collect(0.0F, period, true, events);
    }

    collect(0.0F, last, true, events);
    phase = last;
    fresh = false;
}

void Playhead::moveBackward(float amount, std::span<const Event> events) {
    const float period = getPeriod();
    const float end = phase + amount;
    if (end >= 0.0F) {
        collect(phase, end, fresh, events);
        phase = end;
        fresh = false;
        return;
    }

    float last = std::fmod(-end, period);
    if (last == 0.0F) {
        last = period;
    }

    const double whole = std::round((static_cast<double>(-end) - last) / period);
    wraps = -(whole + 1.0);
    const bool reportsAll = whole + 2.0 <= kMaxReportedPasses;
    const int reported = reportsAll ? static_cast<int>(whole) : kMaxReportedPasses - 1;
    if (reportsAll) {
        collect(phase, 0.0F, fresh, events);
    }

    for (int pass = 0; pass < reported; ++pass) {
        collect(period, 0.0F, true, events);
    }

    collect(period, period - last, true, events);
    phase = period - last;
    fresh = false;
}

// The events of a playhead that turns at the ends lie at their times going forward and again, between the ends, at the mirrored phases coming back, so the phases of the cycle run through them in order.
void Playhead::collect(float from, float to, bool withStart, std::span<const Event> events) {
    const bool forward = to > from || (to == from && speed >= 0.0F);
    const bool turns = loop == Loop::PingPong;
    const std::size_t count = events.size();
    if (forward) {
        for (std::size_t event = 0; event < count; ++event) {
            collectAt(events[event].time, event, from, to, true, withStart);
        }

        for (std::size_t event = count; turns && event > 0; --event) {
            const float time = events[event - 1].time;
            if (time > 0.0F && time < duration) {
                collectAt(duration * 2.0F - time, event - 1, from, to, true, withStart);
            }
        }

        return;
    }

    for (std::size_t event = 0; turns && event < count; ++event) {
        const float time = events[event].time;
        if (time > 0.0F && time < duration) {
            collectAt(duration * 2.0F - time, event, from, to, false, withStart);
        }
    }

    for (std::size_t event = count; event > 0; --event) {
        collectAt(events[event - 1].time, event - 1, from, to, false, withStart);
    }
}

void Playhead::collectAt(float at, std::size_t event, float from, float to, bool forward, bool withStart) {
    const bool afterStart = forward ? at > from : at < from;
    const bool beforeEnd = forward ? at <= to : at >= to;
    if ((afterStart || (withStart && at == from)) && beforeEnd) {
        passed.push_back(event);
    }
}

} // namespace haylen::animation
