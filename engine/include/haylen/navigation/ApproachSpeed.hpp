#pragma once

#include <algorithm>
#include <cmath>

namespace haylen::navigation {

// How fast an agent of a crowd walks as its path ends, in 2D and in 3D.
struct ApproachSpeed final {
    float maxSpeed = 0.0F;
    float maxAcceleration = 0.0F;

    // The length of way over which the speed eases out evenly.
    float easing = 0.0F;

    // The speed at a distance from the end, never more than what the acceleration takes away on the way that is left, step by step, so a fast agent stops on its target instead of past it.
    [[nodiscard]] float at(float distance, float deltaSeconds) const noexcept {
        const float eased = maxSpeed * std::min(distance / easing, 1.0F);
        const float half = maxAcceleration * deltaSeconds * 0.5F;
        const float braking = std::sqrt(half * half + 2.0F * maxAcceleration * distance) - half;
        return std::min(eased, braking);
    }
};

} // namespace haylen::navigation
