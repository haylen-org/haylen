#pragma once

#include "haylen/math/Vec2.hpp"

namespace haylen::input {

// The motion of two fingers since they began a pinch: the middle between them, how far apart they are as a share of where they started and how far they turned in radians from -π to π, positive in the direction that turns the x axis toward the y axis. Fingers that meet in one point have no spread and no direction, so a pinch begins once they part, and one whose fingers come too close keeps its last scale and rotation until they part again.
class PinchMotion final {
  public:
    // The smallest distance between two fingers that has a direction, in the units that the pointers report.
    static constexpr float kLeastSpread = 8.0F;

    // Follows the finger that leads, which touched first, and the other one, and returns whether the pinch began.
    bool move(math::Vec2 lead, math::Vec2 other) noexcept;

    [[nodiscard]] bool operator==(const PinchMotion&) const noexcept = default;

    [[nodiscard]] math::Vec2 getCenter() const noexcept {
        return center;
    }

    // How far the middle moved since the pinch began.
    [[nodiscard]] math::Vec2 getTravel() const noexcept {
        return center - startCenter;
    }
    [[nodiscard]] float getScale() const noexcept {
        return scale;
    }
    [[nodiscard]] float getRotation() const noexcept {
        return rotation;
    }

  private:
    bool began = false;
    float startSpread = 0.0F;
    float startAngle = 0.0F;
    math::Vec2 startCenter;
    math::Vec2 center;
    float scale = 1.0F;
    float rotation = 0.0F;
};

} // namespace haylen::input
