#pragma once

#include <limits>

#include "haylen/math/Vec2.hpp"

namespace haylen::math {

// A half-line that starts at the origin, runs along a unit direction and stops after its length. Casts measure their hits as distances from the origin.
struct Ray2D {
    Vec2 origin{};
    Vec2 direction{1.0F, 0.0F};
    float length = std::numeric_limits<float>::infinity();

    // Returns the ray from one point to the other, which points along x with zero length when both points are equal.
    [[nodiscard]] static Ray2D between(Vec2 from, Vec2 to) noexcept {
        const Vec2 offset = to - from;
        const float distance = offset.getLength();
        return {from, distance > 0.0F ? offset / distance : Vec2{1.0F, 0.0F}, distance};
    }

    [[nodiscard]] static Ray2D fromAngle(Vec2 start, float radians, float distance) noexcept {
        return {start, Vec2::fromAngle(radians), distance};
    }

    [[nodiscard]] constexpr Vec2 at(float distance) const noexcept {
        return origin + direction * distance;
    }
    [[nodiscard]] constexpr Vec2 getEndPoint() const noexcept {
        return at(length);
    }

    // The share of the length of the ray that a distance along it covers, from 0 at the origin to 1 at the end, which is 0 for a ray without end or without length.
    [[nodiscard]] constexpr float fractionAt(float distance) const noexcept {
        if (length <= 0.0F || length == std::numeric_limits<float>::infinity()) {
            return 0.0F;
        }

        return distance / length;
    }
};

} // namespace haylen::math
