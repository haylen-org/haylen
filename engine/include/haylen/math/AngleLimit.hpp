#pragma once

#include <algorithm>

#include "haylen/math/Math.hpp"

namespace haylen::math {

// The part of a turn that an angle of the options runs up to. People write it in radians with four digits, such as `3.1416` for half a turn, which rounds up past the exact angle, so a check takes the angle as written, and the code that breaks past the exact one, such as the solver of a joint, takes it from `toExact`.
class AngleLimit final {
  public:
    [[nodiscard]] static constexpr AngleLimit quarterTurn() noexcept {
        return {Math::kHalfPi, 1.5708F};
    }

    [[nodiscard]] static constexpr AngleLimit halfTurn() noexcept {
        return {Math::kPi, 3.1416F};
    }

    [[nodiscard]] static constexpr AngleLimit fullTurn() noexcept {
        return {Math::kTau, 6.2832F};
    }

    // Whether an angle lies from `lower` up to the limit, both included, which no angle that is not a number does.
    [[nodiscard]] constexpr bool holds(float angle, float lower = 0.0F) const noexcept {
        return angle >= lower && angle <= written;
    }

    [[nodiscard]] constexpr bool holdsEitherWay(float angle) const noexcept {
        return holds(angle, -written);
    }

    // The angle that the check of a file compares with and names in its sentence.
    [[nodiscard]] constexpr float getWritten() const noexcept {
        return written;
    }

    [[nodiscard]] constexpr float toExact(float angle) const noexcept {
        return std::clamp(angle, -exact, exact);
    }

  private:
    float exact = 0.0F;
    float written = 0.0F;

    constexpr AngleLimit(float exactAngle, float writtenAngle) noexcept : exact(exactAngle), written(writtenAngle) {}
};

} // namespace haylen::math
