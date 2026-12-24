#pragma once

#include <cmath>
#include <numbers>

namespace haylen::math {

// The phase of a wave that travels, which the waves of the physics and those that a renderer draws share, so they stay together however long an app runs. The turns that the wave made since the start of the time leave in 64 bits, with operations that every platform rounds the same way, and what is left fits the precision of a float.
class WavePhase final {
  public:
    // Returns the phase in radians of a wave that started at `phase` and turns by `frequency` radians in each second, at the time in seconds.
    [[nodiscard]] static float at(float phase, float frequency, double time) noexcept {
        const double travelled = static_cast<double>(frequency) * time;
        const double turns = std::trunc(travelled / kTurn);
        return phase - static_cast<float>(travelled - turns * kTurn);
    }

  private:
    static constexpr double kTurn = 2.0 * std::numbers::pi;
};

} // namespace haylen::math
