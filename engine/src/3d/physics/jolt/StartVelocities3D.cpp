#include "3d/physics/jolt/StartVelocities3D.hpp"

#include <Jolt/Physics/Body/BodyLockInterface.h>
#include <Jolt/Physics/PhysicsSystem.h>

namespace haylen::physics3d::jolt {

StartVelocities3D::StartVelocities3D(JPH::uint maxBodies) : entries(maxBodies) {}

void StartVelocities3D::OnStep(const JPH::PhysicsStepListenerContext& context) {
    ++step;
    const JPH::PhysicsSystem& system = *context.mPhysicsSystem;
    const JPH::BodyLockInterfaceNoLock& bodies = system.GetBodyLockInterfaceNoLock();
    const JPH::BodyID* active = system.GetActiveBodiesUnsafe(JPH::EBodyType::RigidBody);
    const JPH::uint count = system.GetNumActiveBodies(JPH::EBodyType::RigidBody);
    for (JPH::uint index = 0; index < count; ++index) {
        const JPH::Body* body = bodies.TryGetBody(active[index]);
        if (body == nullptr) {
            continue;
        }

        Entry& entry = entries[active[index].GetIndex()];
        body->GetLinearVelocity().StoreFloat3(&entry.linear);
        body->GetAngularVelocity().StoreFloat3(&entry.angular);
        entry.step = step;
    }
}

JPH::Vec3 StartVelocities3D::getPointVelocity(const JPH::Body& body, JPH::RVec3Arg point) const noexcept {
    const Entry& entry = entries[body.GetID().GetIndex()];
    if (entry.step != step) {
        return JPH::Vec3::sZero();
    }

    const JPH::Vec3 linear(entry.linear);
    const JPH::Vec3 angular(entry.angular);
    const JPH::Vec3 arm = JPH::Vec3(point - body.GetCenterOfMassPosition());
    return linear + angular.Cross(arm);
}

} // namespace haylen::physics3d::jolt
