#pragma once

#include <cmath>
#include <cstddef>

namespace haylen::particles {

// The moments at which the particles of an emitter record the points of their trails, as far apart as the lifetime of a trail shares among its points, so a trail lasts as long at every frame rate. All particles record at the same moments, so each point of a trail is as old as the same point of every other trail.
class TrailClock final {
  public:
    // Moves on by the seconds and returns how many points came due since the last call, at most the points of a whole trail.
    [[nodiscard]] std::size_t advance(float deltaSeconds, float lifetime, std::size_t length) noexcept {
        if (length == 0) {
            return 0;
        }

        const float interval = lifetime / static_cast<float>(length);
        elapsed += deltaSeconds;
        const float due = std::floor(elapsed / interval);
        elapsed = std::fmod(elapsed, interval);
        return due < static_cast<float>(length) ? static_cast<std::size_t>(due) : length;
    }

    void restart() noexcept {
        elapsed = 0.0F;
    }

  private:
    float elapsed = 0.0F;
};

} // namespace haylen::particles
