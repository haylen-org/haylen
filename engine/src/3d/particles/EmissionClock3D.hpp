#pragma once

#include <cstddef>
#include <vector>

#include "haylen/3d/particles/EmitterConfig3D.hpp"
#include "haylen/math/Random.hpp"

namespace haylen::particles3d {

// Follows the emission cycle of an emitter: its delay, its duration, the firings of its bursts and the fractions of particles that the rates owe, and tells how many particles each step spawns.
class EmissionClock3D final {
  public:
    // The particles that one step emits: its bursts at the position, then those of its rate and its distance along the way the emitter moved, which spread over `span` seconds before the final `rest` seconds of the step.
    struct Emission {
        std::size_t bursts = 0;
        std::size_t spread = 0;
        float span = 0.0F;
        float rest = 0.0F;
    };

    // Takes the cycle and the bursts of a configuration and goes on from the moment the clock shows, so a burst whose time has passed waits for the next cycle.
    void configure(const EmitterConfig3D& config);
    void restart(const EmitterConfig3D& config) noexcept;
    void clearDebts() noexcept;

    // Moves the clock by the seconds of a step in which the emitter moved the distance, emitting at the rate, and ends the emission of a cycle that plays once by clearing `emitting`. A step that spans several loops fires the bursts of each, the whole loops inside it with the average count of their bursts.
    [[nodiscard]] Emission plan(const EmitterConfig3D& config, float deltaSeconds, float distance, float rate, bool& emitting, math::Random& random);

    // The seconds from the start of the emission until everything that its cycle emits came once.
    [[nodiscard]] float getCycleSeconds(const EmitterConfig3D& config) const noexcept {
        const float last = firings.empty() ? 0.0F : firings.back().time;
        return config.delay + (config.cycle == EmitterConfig3D::Cycle::Endless ? last : config.duration);
    }

    [[nodiscard]] double getTime() const noexcept {
        return time;
    }

    // The share of the emission cycle, where an endless emitter starts over every second.
    [[nodiscard]] float getProgress(const EmitterConfig3D& config) const noexcept;

    [[nodiscard]] static std::size_t pick(EmitterConfig3D::CountRange range, math::Random& random) noexcept;

  private:
    // One firing of a burst, which repeats every interval for its cycles.
    struct Firing {
        float time = 0.0F;
        std::size_t burst = 0;
    };

    // How many particles the bursts that the time reached since the last call spawn.
    [[nodiscard]] double takeBursts(const EmitterConfig3D& config, math::Random& random);

    // Moves the time of a cycle that ends inside the step, and returns the particles of its bursts and the seconds of the step that emit.
    [[nodiscard]] double finishCycle(const EmitterConfig3D& config, float deltaSeconds, float& emitted, bool& emitting, math::Random& random);

    std::vector<Firing> firings;
    std::size_t next = 0;
    // An endless emitter runs for months, so its time keeps the precision of its first second.
    double time = 0.0;
    float delayLeft = 0.0F;
    float rateDebt = 0.0F;
    float distanceDebt = 0.0F;
};

} // namespace haylen::particles3d
