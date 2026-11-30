#include "3d/physics/jolt/TrackedConstraint3D.hpp"

#include "3d/physics/jolt/VehicleConstraintBuilder3D.hpp"

namespace haylen::physics3d::jolt {

TrackedConstraint3D::TrackedConstraint3D(JPH::PhysicsSystem& physics, JPH::Body& chassis, const TrackedVehicle3D::Options& options) : system(physics) {
    JPH::VehicleConstraintSettings settings = VehicleConstraintBuilder3D::describe(options);
    for (const TrackedVehicle3D::Wheel& wheel : options.wheels) {
        JPH::Ref<JPH::WheelSettingsTV> joltWheel = new JPH::WheelSettingsTV;
        VehicleConstraintBuilder3D::setWheel(*joltWheel, wheel);
        joltWheel->mLongitudinalFriction = wheel.longitudinalFriction;
        joltWheel->mLateralFriction = wheel.lateralFriction;
        settings.mWheels.push_back(joltWheel.GetPtr());
    }

    JPH::Ref<JPH::TrackedVehicleControllerSettings> controller = new JPH::TrackedVehicleControllerSettings;
    VehicleConstraintBuilder3D::setEngine(controller->mEngine, options.engine);
    VehicleConstraintBuilder3D::setGearbox(controller->mTransmission, options.gearbox);
    setTrack(controller->mTracks[static_cast<int>(JPH::ETrackSide::Left)], options.leftTrack);
    setTrack(controller->mTracks[static_cast<int>(JPH::ETrackSide::Right)], options.rightTrack);
    settings.mController = controller.GetPtr();
    constraint = VehicleConstraintBuilder3D::add(system, chassis, settings);
}

TrackedConstraint3D::~TrackedConstraint3D() {
    VehicleConstraintBuilder3D::remove(system, *constraint);
}

void TrackedConstraint3D::setTrack(JPH::VehicleTrackSettings& target, const TrackedVehicle3D::Track& track) {
    target.mDrivenWheel = static_cast<JPH::uint>(track.drivenWheel);
    for (const std::size_t wheel : track.wheels) {
        target.mWheels.push_back(static_cast<JPH::uint>(wheel));
    }

    target.mInertia = track.inertia;
    target.mAngularDamping = track.angularDamping;
    target.mMaxBrakeTorque = track.maxBrakeTorque;
    target.mDifferentialRatio = track.differentialRatio;
}

JPH::TrackedVehicleController& TrackedConstraint3D::getController() const {
    return *static_cast<JPH::TrackedVehicleController*>(constraint->GetController());
}

// The ratios alone do not move a vehicle whose throttle is closed, so only the throttle and the brake wake it.
void TrackedConstraint3D::setInput(const TrackedVehicle3D::Input& value) {
    getController().SetDriverInput(value.forward, value.leftRatio, value.rightRatio, value.brake);
    if (value.forward != 0.0F || value.brake != 0.0F) {
        VehicleConstraintBuilder3D::wake(system, *constraint);
    }
}

float TrackedConstraint3D::getEngineRPM() const {
    return getController().GetEngine().GetCurrentRPM();
}

int TrackedConstraint3D::getGear() const {
    return getController().GetTransmission().GetCurrentGear();
}

void TrackedConstraint3D::setGear(int value) {
    getController().GetTransmission().Set(value, 1.0F);
}

VehicleWheelState3D TrackedConstraint3D::getWheel(std::size_t index) const {
    return VehicleConstraintBuilder3D::readWheel(*constraint, index);
}

} // namespace haylen::physics3d::jolt
