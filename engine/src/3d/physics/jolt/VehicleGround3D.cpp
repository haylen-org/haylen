#include "3d/physics/jolt/VehicleGround3D.hpp"

#include <Jolt/Physics/Body/BodyInterface.h>

#include <cmath>

namespace haylen::physics3d::jolt {

void VehicleGround3D::read(const JPH::VehicleConstraint& vehicle) {
    for (std::size_t index = 0; index < lengths.size(); ++index) {
        lengths[index] = vehicle.GetWheel(static_cast<JPH::uint>(index))->GetSuspensionLength();
    }
}

// A move within the slop of the contacts is what the solver leaves between bodies at rest, such as after a shift of the origin.
void VehicleGround3D::check(const JPH::VehicleConstraint& vehicle, JPH::PhysicsSystem& system) const {
    const JPH::Body& chassis = *vehicle.GetVehicleBody();
    if (chassis.IsActive()) {
        return;
    }

    const float slop = system.GetPhysicsSettings().mPenetrationSlop;
    for (std::size_t index = 0; index < lengths.size(); ++index) {
        const float length = vehicle.GetWheel(static_cast<JPH::uint>(index))->GetSuspensionLength();
        if (std::abs(length - lengths[index]) > slop) {
            system.GetBodyInterfaceNoLock().ActivateBody(chassis.GetID());
            return;
        }
    }
}

} // namespace haylen::physics3d::jolt
