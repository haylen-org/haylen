#pragma once

#include <array>
#include <cstddef>
#include <span>

#include "haylen/3d/physics/Body3D.hpp"
#include "haylen/3d/physics/ContactPoint3D.hpp"
#include "haylen/math/Vec3.hpp"

namespace haylen::physics3d {

// A contact between two bodies of a 3D world that a step began, kept or ended. The normal is a unit vector from the first body toward the second, the speed is how fast the bodies closed in along it before the step solved them, in meters per second, the tangent impulse is the friction that the solver applied to the whole contact in the last collision step, in newton seconds, since friction is solved for each contact and not for each point, and the points are where they touch. A contact that ended has no normal, speed, friction or points.
struct ContactEvent3D {
    static constexpr std::size_t kMaxPoints = 4;

    Body3D first;
    Body3D second;
    math::Vec3 normal{};
    float speed = 0.0F;
    float tangentImpulse = 0.0F;
    std::array<ContactPoint3D, kMaxPoints> points{};
    std::size_t pointCount = 0;

    [[nodiscard]] std::span<const ContactPoint3D> getPoints() const noexcept {
        return {points.data(), pointCount};
    }
};

} // namespace haylen::physics3d
