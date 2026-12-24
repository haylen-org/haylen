#include "3d/particles/EmissionClock3D.hpp"

#include <algorithm>
#include <cmath>
#include <tuple>

namespace haylen::particles3d {

void EmissionClock3D::configure(const EmitterConfig3D& config) {
    firings.clear();
    for (std::size_t index = 0; index < config.bursts.size(); ++index) {
        const EmitterConfig3D::Burst& burst = config.bursts[index];
        for (int cycle = 0; cycle < burst.cycles; ++cycle) {
            firings.push_back({.time = burst.time + burst.interval * static_cast<float>(cycle), .burst = index});
        }
    }

    // Two firings of one burst at one time are the same, so this sort keeps the order of the bursts without the buffer that a stable sort allocates.
    std::ranges::sort(firings, [](const Firing& lhs, const Firing& rhs) { return std::tie(lhs.time, lhs.burst) < std::tie(rhs.time, rhs.burst); });

    // The firings up to the time of the clock are over, while a clock that has not run yet still has those of its first moment to come.
    const auto coming = time > 0.0 ? std::ranges::upper_bound(firings, time, {}, &Firing::time) : firings.begin();
    next = static_cast<std::size_t>(coming - firings.begin());
}

void EmissionClock3D::restart(const EmitterConfig3D& config) noexcept {
    time = 0.0;
    delayLeft = config.delay;
    next = 0;
    clearDebts();
}

void EmissionClock3D::clearDebts() noexcept {
    rateDebt = 0.0F;
    distanceDebt = 0.0F;
}

float EmissionClock3D::getProgress(const EmitterConfig3D& config) const noexcept {
    return static_cast<float>(config.cycle != EmitterConfig3D::Cycle::Endless ? time / config.duration : time - std::floor(time));
}

std::size_t EmissionClock3D::pick(EmitterConfig3D::CountRange range, math::Random& random) noexcept {
    if (range.min == range.max) {
        return range.min;
    }

    return range.min + static_cast<std::size_t>(random.nextU64() % (range.max - range.min + 1));
}

double EmissionClock3D::takeBursts(const EmitterConfig3D& config, math::Random& random) {
    double count = 0.0;
    while (next < firings.size() && firings[next].time <= time) {
        const EmitterConfig3D::Burst& burst = config.bursts[firings[next++].burst];
        if (burst.probability >= 1.0F || random.chance(burst.probability)) {
            count += static_cast<double>(pick(burst.count, random));
        }
    }

    return count;
}

// Every whole loop fires all the bursts, and the last partial loop fires the bursts it reaches.
double EmissionClock3D::finishCycle(const EmitterConfig3D& config, float deltaSeconds, float& emitted, bool& emitting, math::Random& random) {
    const auto left = static_cast<float>(config.duration - time);
    time = config.duration;
    double due = takeBursts(config, random);
    if (config.cycle == EmitterConfig3D::Cycle::Once) {
        emitting = false;
        emitted = left;
        return due;
    }

    const float rest = deltaSeconds - left;
    const float partial = std::fmod(rest, config.duration);
    double everyBurst = 0.0;
    for (const Firing& firing : firings) {
        const EmitterConfig3D::Burst& burst = config.bursts[firing.burst];
        everyBurst += static_cast<double>(burst.probability) * 0.5 * static_cast<double>(burst.count.min + burst.count.max);
    }

    due += everyBurst * static_cast<double>(std::round((rest - partial) / config.duration));
    if (partial > 0.0F) {
        time = partial;
        next = 0;
        due += takeBursts(config, random);
    }

    return due;
}

EmissionClock3D::Emission EmissionClock3D::plan(const EmitterConfig3D& config, float deltaSeconds, float distance, float rate, bool& emitting, math::Random& random) {
    if (!emitting) {
        clearDebts();
        return {};
    }

    if (!(deltaSeconds > 0.0F)) {
        return {};
    }

    if (delayLeft > 0.0F) {
        delayLeft -= deltaSeconds;
        if (delayLeft > 0.0F) {
            return {};
        }

        deltaSeconds = -delayLeft;
        delayLeft = 0.0F;
    }

    const bool endless = config.cycle == EmitterConfig3D::Cycle::Endless;
    if (!endless && time >= config.duration) {
        time = 0.0;
        next = 0;
    }

    float emitted = deltaSeconds;
    double due = 0.0;
    if (endless || deltaSeconds < config.duration - time) {
        time += deltaSeconds;
        due = takeBursts(config, random);
    } else {
        due = finishCycle(config, deltaSeconds, emitted, emitting, random);
    }

    // Fractional particles carry over, so low rates still emit on average at the requested pace.
    rateDebt += rate * emitted;
    distanceDebt += distance * config.rateOverDistance;
    const float whole = std::floor(rateDebt) + std::floor(distanceDebt);
    rateDebt -= std::floor(rateDebt);
    distanceDebt -= std::floor(distanceDebt);
    const auto limit = static_cast<double>(config.maxParticles);
    return {
        .bursts = due < limit ? static_cast<std::size_t>(due) : config.maxParticles,
        .spread = static_cast<double>(whole) < limit ? static_cast<std::size_t>(whole) : config.maxParticles,
        .span = emitted,
        .rest = deltaSeconds - emitted,
    };
}

} // namespace haylen::particles3d
