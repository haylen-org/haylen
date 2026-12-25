#pragma once

#include <optional>

#include "haylen/math/Vec2.hpp"

namespace haylen::physics2d {

// The surface of a body or of a part of a compound. The density gives the part its mass from its area, rolling resistance slows round parts that roll on others, and a tangent speed in world units per second turns the surface into a conveyor that carries touching bodies clockwise around it as seen on screen. A one-way direction in the space of the body makes the part a platform that only blocks bodies on the side the direction points to, so `{0, -1}` on an unrotated body makes a platform that bodies jump through from below and land on from above.
struct PhysicsMaterial2D {
    float density = 1.0F;
    float friction = 0.6F;
    float restitution = 0.0F;
    float rollingResistance = 0.0F;
    float tangentSpeed = 0.0F;
    std::optional<math::Vec2> oneWay{};

    [[nodiscard]] friend bool operator==(const PhysicsMaterial2D&, const PhysicsMaterial2D&) noexcept = default;

    // Throws `std::invalid_argument` for a density, friction, restitution or rolling resistance that is negative or not finite, a tangent speed that is not finite and a one-way direction that is zero or not finite.
    void validate() const;
};

} // namespace haylen::physics2d
