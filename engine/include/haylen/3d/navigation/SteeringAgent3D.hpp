#pragma once

#include <span>

#include "haylen/math/Sphere3D.hpp"
#include "haylen/math/Vec3.hpp"

namespace haylen::navigation3d {

// A moving body for steering behaviors in meters, such as a bird, a fish or a drone. Each behavior returns the velocity change it wants, and `apply` turns the velocity toward the sum of those changes.
struct SteeringAgent3D {
    math::Vec3 position;
    math::Vec3 velocity;
    float maxSpeed = 3.5F;
    float maxForce = 8.0F;

    // Heads for the target at full speed. An agent already on the target wants to stop. Throws `std::invalid_argument` for a position or a target that is not finite.
    [[nodiscard]] math::Vec3 seek(math::Vec3 target) const;

    // Heads away from the threat at full speed. An agent right on the threat has no way away from it and wants to stop. Throws `std::invalid_argument` for a position or a threat that is not finite.
    [[nodiscard]] math::Vec3 flee(math::Vec3 threat) const;

    // Seeks the target and slows down linearly inside the slowing radius, stopping on it.
    [[nodiscard]] math::Vec3 arrive(math::Vec3 target, float slowingRadius) const noexcept;

    // Pushes away from every neighbor closer than the radius, harder the closer it is. A neighbor on the exact same spot gives no direction and is ignored.
    [[nodiscard]] math::Vec3 separation(std::span<const math::Vec3> neighbors, float radius) const noexcept;

    // Turns toward the average velocity of the neighbors at full speed, which keeps a flock heading the same way.
    [[nodiscard]] math::Vec3 alignment(std::span<const math::Vec3> neighborVelocities) const;

    // Seeks the center of the neighbors, which keeps a flock together.
    [[nodiscard]] math::Vec3 cohesion(std::span<const math::Vec3> neighborPositions) const;

    // Swerves around the closest sphere that the path ahead of the agent enters within the look-ahead distance, sideways and harder the closer it is, the obstacle avoidance of Reynolds. Spheres should include the radius of the agent.
    [[nodiscard]] math::Vec3 avoid(std::span<const math::Sphere3D> obstacles, float lookAhead) const;

    // Changes the velocity by the wanted amount at up to `maxForce` per second, caps the speed at `maxSpeed` and moves the agent.
    void apply(math::Vec3 force, float deltaSeconds) noexcept;

    // Shortens a vector to the length when it is longer.
    [[nodiscard]] static math::Vec3 clampLength(math::Vec3 vector, float length) noexcept;
};

} // namespace haylen::navigation3d
