#pragma once

#include <Jolt/Jolt.h>

#include <Jolt/Physics/Body/Body.h>
#include <Jolt/Physics/PhysicsSystem.h>

#include "haylen/3d/physics/Body3D.hpp"

namespace haylen::physics3d::jolt {

// Combines the friction and the restitution of two touching bodies by the rules of the bodies, of which the one that comes later in `Body3D::CombineRule` wins. Jolt calls the combine functions on the threads of the step with the bodies alone, so the rules of a body live in the lowest bits of its user data, below the switches of its events that `BodyEvents3D` keeps.
class Materials3D final {
  public:
    // Makes the physics system combine by the rules of its bodies.
    static void install(JPH::PhysicsSystem& system);

    [[nodiscard]] static Body3D::CombineRule getRule(const JPH::Body& body, Body3D::Material which) noexcept;
    static void setRule(JPH::Body& body, Body3D::Material which, Body3D::CombineRule value) noexcept;

  private:
    static constexpr JPH::uint64 kRuleBits = 2;
    static constexpr JPH::uint64 kRuleMask = (JPH::uint64{1} << kRuleBits) - 1;

    [[nodiscard]] static JPH::uint64 shiftOf(Body3D::Material which) noexcept;
    [[nodiscard]] static float combineFriction(const JPH::Body& first, const JPH::SubShapeID& firstPart, const JPH::Body& second, const JPH::SubShapeID& secondPart);
    [[nodiscard]] static float combineRestitution(const JPH::Body& first, const JPH::SubShapeID& firstPart, const JPH::Body& second, const JPH::SubShapeID& secondPart);
};

} // namespace haylen::physics3d::jolt
