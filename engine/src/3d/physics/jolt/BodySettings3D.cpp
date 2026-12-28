#include "3d/physics/jolt/BodySettings3D.hpp"

namespace haylen::physics3d::jolt {

BodySettings3D BodySettings3D::of(const JPH::Body& body) {
    const JPH::MotionProperties& motion = *body.GetMotionPropertiesUnchecked();
    BodySettings3D settings{
        .type = body.GetMotionType(),
        .quality = motion.GetMotionQuality(),
        .axes = motion.GetAllowedDOFs(),
        .userData = body.GetUserData(),
        .sensor = body.IsSensor(),
        .collideKinematicVsNonDynamic = body.GetCollideKinematicVsNonDynamic(),
        .enhancedInternalEdgeRemoval = body.GetEnhancedInternalEdgeRemoval(),
        .contactCacheInvalid = body.IsCollisionCacheInvalid(),
        .friction = body.GetFriction(),
        .restitution = body.GetRestitution(),
        .linearDamping = motion.GetLinearDamping(),
        .angularDamping = motion.GetAngularDamping(),
        .gravityFactor = motion.GetGravityFactor(),
        .maxLinearVelocity = motion.GetMaxLinearVelocity(),
        .maxAngularVelocity = motion.GetMaxAngularVelocity(),
    };

    if (body.IsDynamic()) {
        settings.inverseMass = motion.GetInverseMass();
        settings.inverseInertia = motion.GetInverseInertiaDiagonal();
        settings.inertiaRotation = motion.GetInertiaRotation();
    }

    return settings;
}

void BodySettings3D::applyTo(JPH::Body& body) const {
    JPH::MotionProperties& motion = *body.GetMotionPropertiesUnchecked();
    body.SetUserData(userData);
    body.SetIsSensor(sensor);
    body.SetCollideKinematicVsNonDynamic(collideKinematicVsNonDynamic);
    body.SetEnhancedInternalEdgeRemoval(enhancedInternalEdgeRemoval);
    body.SetFriction(friction);
    body.SetRestitution(restitution);
    motion.SetLinearDamping(linearDamping);
    motion.SetAngularDamping(angularDamping);
    motion.SetGravityFactor(gravityFactor);
    motion.SetMaxLinearVelocity(maxLinearVelocity);
    motion.SetMaxAngularVelocity(maxAngularVelocity);
    if (type == JPH::EMotionType::Dynamic) {
        motion.SetInverseMass(inverseMass);
        motion.SetInverseInertia(inverseInertia, inertiaRotation);
    }
}

} // namespace haylen::physics3d::jolt
