#pragma once

#include <Jolt/Jolt.h>

#include <Jolt/Physics/Body/AllowedDOFs.h>
#include <Jolt/Physics/Body/Body.h>
#include <Jolt/Physics/Body/MotionQuality.h>
#include <Jolt/Physics/Body/MotionType.h>

namespace haylen::physics3d::jolt {

// The settings of a rigid body that the setters of the engine change and that Jolt leaves out of its states, which hold only what a step advances. The mass is that of a dynamic body, since no other body has one.
struct BodySettings3D {
    JPH::EMotionType type = JPH::EMotionType::Static;
    JPH::EMotionQuality quality = JPH::EMotionQuality::Discrete;
    JPH::EAllowedDOFs axes = JPH::EAllowedDOFs::All;
    JPH::uint64 userData = 0;
    bool sensor = false;
    bool collideKinematicVsNonDynamic = false;
    bool enhancedInternalEdgeRemoval = false;
    bool contactCacheInvalid = false;
    float friction = 0.0F;
    float restitution = 0.0F;
    float linearDamping = 0.0F;
    float angularDamping = 0.0F;
    float gravityFactor = 0.0F;
    float maxLinearVelocity = 0.0F;
    float maxAngularVelocity = 0.0F;
    float inverseMass = 0.0F;
    JPH::Vec3 inverseInertia = JPH::Vec3::sZero();
    JPH::Quat inertiaRotation = JPH::Quat::sIdentity();

    [[nodiscard]] static BodySettings3D of(const JPH::Body& body);

    // Gives the body every value that it takes without its physics system.
    void applyTo(JPH::Body& body) const;
};

} // namespace haylen::physics3d::jolt
