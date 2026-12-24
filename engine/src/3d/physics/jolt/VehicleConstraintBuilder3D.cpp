#include "3d/physics/jolt/VehicleConstraintBuilder3D.hpp"

#include <Jolt/Physics/Vehicle/VehicleCollisionTester.h>

#include <memory>

#include "3d/physics/jolt/Converter3D.hpp"
#include "3d/physics/jolt/VehicleGround3D.hpp"

namespace haylen::physics3d::jolt {

void VehicleConstraintBuilder3D::setEngine(JPH::VehicleEngineSettings& target, const VehicleEngine3D& engine) {
    target.mMaxTorque = engine.maxTorque;
    target.mMinRPM = engine.minRPM;
    target.mMaxRPM = engine.maxRPM;
    target.mInertia = engine.inertia;
    target.mAngularDamping = engine.angularDamping;
}

void VehicleConstraintBuilder3D::setGearbox(JPH::VehicleTransmissionSettings& target, const VehicleGearbox3D& gearbox) {
    target.mMode = gearbox.mode == VehicleGearbox3D::Mode::Automatic ? JPH::ETransmissionMode::Auto : JPH::ETransmissionMode::Manual;
    target.mGearRatios.assign(gearbox.gearRatios.begin(), gearbox.gearRatios.end());
    target.mReverseGearRatios.assign(gearbox.reverseGearRatios.begin(), gearbox.reverseGearRatios.end());
    target.mSwitchTime = gearbox.switchTime;
    target.mClutchReleaseTime = gearbox.clutchReleaseTime;
    target.mSwitchLatency = gearbox.switchLatency;
    target.mShiftUpRPM = gearbox.shiftUpRPM;
    target.mShiftDownRPM = gearbox.shiftDownRPM;
    target.mClutchStrength = gearbox.clutchStrength;
}

JPH::Ref<JPH::VehicleConstraint> VehicleConstraintBuilder3D::add(JPH::PhysicsSystem& system, JPH::Body& chassis, const JPH::VehicleConstraintSettings& settings) {
    JPH::Ref<JPH::VehicleConstraint> constraint = new JPH::VehicleConstraint(chassis, settings);
    const JPH::Ref<JPH::VehicleCollisionTester> tester = new JPH::VehicleCollisionTesterCastCylinder(chassis.GetObjectLayer());
    constraint->SetVehicleCollisionTester(tester);

    const auto ground = std::make_shared<VehicleGround3D>(settings.mWheels.size());
    // clang-format off
    constraint->SetPreStepCallback([ground, tester](JPH::VehicleConstraint& vehicle, const JPH::PhysicsStepListenerContext&) {
        tester->SetObjectLayer(vehicle.GetVehicleBody()->GetObjectLayer());
        ground->read(vehicle);
    });
    constraint->SetPostCollideCallback([ground](JPH::VehicleConstraint& vehicle, const JPH::PhysicsStepListenerContext& context) {
        ground->check(vehicle, *context.mPhysicsSystem);
    });
    // clang-format on
    system.AddConstraint(constraint);
    system.AddStepListener(constraint);
    return constraint;
}

void VehicleConstraintBuilder3D::remove(JPH::PhysicsSystem& system, JPH::VehicleConstraint& constraint) {
    system.RemoveStepListener(&constraint);
    system.RemoveConstraint(&constraint);
}

void VehicleConstraintBuilder3D::wake(JPH::PhysicsSystem& system, const JPH::VehicleConstraint& constraint) {
    const JPH::Body& chassis = *constraint.GetVehicleBody();
    if (chassis.IsInBroadPhase()) {
        system.GetBodyInterfaceNoLock().ActivateBody(chassis.GetID());
    }
}

// The model of a wheel has its axle along x and its up along y.
VehicleWheelState3D VehicleConstraintBuilder3D::readWheel(const JPH::VehicleConstraint& constraint, std::size_t index) {
    const auto wheelIndex = static_cast<JPH::uint>(index);
    const JPH::Wheel& wheel = *constraint.GetWheel(wheelIndex);
    const JPH::RMat44 transform = constraint.GetWheelWorldTransform(wheelIndex, JPH::Vec3::sAxisX(), JPH::Vec3::sAxisY());
    VehicleWheelState3D state{.transform = {.position = Converter3D::fromJolt(transform.GetTranslation()), .rotation = Converter3D::fromJolt(transform.GetQuaternion())}};
    state.contact = wheel.HasContact();
    if (state.contact) {
        state.groundId = Converter3D::fromJoltBody(wheel.GetContactBodyID());
        state.contactPoint = Converter3D::fromJolt(wheel.GetContactPosition());
        state.contactNormal = Converter3D::fromJolt(wheel.GetContactNormal());
    }

    state.suspensionLength = wheel.GetSuspensionLength();
    state.angularVelocity = wheel.GetAngularVelocity();
    state.steerAngle = wheel.GetSteerAngle();
    return state;
}

} // namespace haylen::physics3d::jolt
