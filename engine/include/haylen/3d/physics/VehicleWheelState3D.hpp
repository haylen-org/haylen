#pragma once

#include <cstdint>
#include <optional>

#include "haylen/3d/physics/Body3D.hpp"
#include "haylen/math/Vec3.hpp"

namespace haylen::physics3d {

// A wheel of a 3D vehicle as the last step left it: where its model goes in the world, with its axle along the x axis of the model, whether it touches the ground, what and where it touches, how long its suspension is in meters, how fast it spins in radians per second, its steering angle in radians around the up axis of the chassis, above 0 for a wheel turned to the left, and how much its tire slips on the ground, as the slip ratio along it and the slip angle across it in radians, which stay near 0 while the tire holds. A wheel of a track reports no steering and no slip, which stay 0. The backend fills `groundId` with the id of the body of the simulation, which the vehicle turns into `ground`.
struct VehicleWheelState3D {
    Body3D::Transform transform{};
    bool contact = false;
    std::optional<Body3D> ground{};
    std::optional<std::uint64_t> groundId{};
    math::Vec3 contactPoint{};
    math::Vec3 contactNormal{};
    float suspensionLength = 0.0F;
    float angularVelocity = 0.0F;
    float steerAngle = 0.0F;
    float longitudinalSlip = 0.0F;
    float lateralSlip = 0.0F;
};

} // namespace haylen::physics3d
