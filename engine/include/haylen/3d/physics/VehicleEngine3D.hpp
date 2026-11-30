#pragma once

namespace haylen::physics3d {

// The engine of a 3D vehicle: the most torque it gives in newton meters, the range of its revolutions per minute, the inertia of its moving parts in kilograms times square meters and how fast they slow by themselves.
struct VehicleEngine3D {
    float maxTorque = 500.0F;
    float minRPM = 1000.0F;
    float maxRPM = 6000.0F;
    float inertia = 0.5F;
    float angularDamping = 0.2F;
};

} // namespace haylen::physics3d
