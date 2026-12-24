#pragma once

#include <Jolt/Jolt.h>

#include <Jolt/Physics/PhysicsSystem.h>
#include <Jolt/Physics/Vehicle/VehicleConstraint.h>
#include <Jolt/Physics/Vehicle/VehicleEngine.h>
#include <Jolt/Physics/Vehicle/VehicleTransmission.h>

#include <cstddef>

#include "3d/physics/jolt/Converter3D.hpp"
#include "haylen/3d/physics/VehicleEngine3D.hpp"
#include "haylen/3d/physics/VehicleGearbox3D.hpp"
#include "haylen/3d/physics/VehicleWheelState3D.hpp"

namespace haylen::physics3d::jolt {

// What the vehicle constraints of the wheeled and the tracked vehicles share: the settings of the chassis, of every wheel, of the engine and of the gearbox, the constraint that Jolt runs as a step listener of the physics system before every collision step, and the state of a wheel.
class VehicleConstraintBuilder3D final {
  public:
    // Returns the settings of the constraint of the options of a vehicle, without its wheels and its controller.
    template <typename Options> [[nodiscard]] static JPH::VehicleConstraintSettings describe(const Options& options) {
        JPH::VehicleConstraintSettings settings;
        settings.mUp = Converter3D::toJolt(options.up).Normalized();
        settings.mForward = Converter3D::toJolt(options.forward).Normalized();
        settings.mMaxPitchRollAngle = options.maxPitchRollAngle;
        return settings;
    }

    // Sets what every wheel has, its place, suspension and size, on the settings of a wheel of its kind.
    template <typename Wheel> static void setWheel(JPH::WheelSettings& target, const Wheel& wheel) {
        target.mPosition = Converter3D::toJolt(wheel.position);
        target.mSuspensionDirection = Converter3D::toJolt(wheel.suspensionDirection).Normalized();
        target.mWheelUp = Converter3D::toJolt(wheel.up).Normalized();
        target.mWheelForward = Converter3D::toJolt(wheel.forward).Normalized();
        target.mSuspensionMinLength = wheel.suspensionMinLength;
        target.mSuspensionMaxLength = wheel.suspensionMaxLength;
        target.mSuspensionSpring.mFrequency = wheel.suspensionFrequency;
        target.mSuspensionSpring.mDamping = wheel.suspensionDamping;
        target.mRadius = wheel.radius;
        target.mWidth = wheel.width;
    }

    static void setEngine(JPH::VehicleEngineSettings& target, const VehicleEngine3D& engine);
    static void setGearbox(JPH::VehicleTransmissionSettings& target, const VehicleGearbox3D& gearbox);

    // Makes the constraint on the chassis, whose wheels cast cylinders down to the ground, which ride over edges more smoothly than rays, with the layer that the chassis has in each step, so they find what its mask takes. The constraint drives the chassis until `remove` takes it out.
    [[nodiscard]] static JPH::Ref<JPH::VehicleConstraint> add(JPH::PhysicsSystem& system, JPH::Body& chassis, const JPH::VehicleConstraintSettings& settings);
    static void remove(JPH::PhysicsSystem& system, JPH::VehicleConstraint& constraint);

    // Wakes a chassis in the simulation, which a sleeping vehicle needs for an input that moves it.
    static void wake(JPH::PhysicsSystem& system, const JPH::VehicleConstraint& constraint);

    // Returns what every wheel reports after the last step: its transform, contact, suspension and spin.
    [[nodiscard]] static VehicleWheelState3D readWheel(const JPH::VehicleConstraint& constraint, std::size_t index);
};

} // namespace haylen::physics3d::jolt
