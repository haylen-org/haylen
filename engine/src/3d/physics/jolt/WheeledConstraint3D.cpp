#include "3d/physics/jolt/WheeledConstraint3D.hpp"

#include <Jolt/Physics/Vehicle/MotorcycleController.h>

#include "3d/physics/jolt/Converter.hpp"
#include "3d/physics/jolt/VehicleConstraintBuilder3D.hpp"

namespace haylen::physics3d::jolt {

WheeledConstraint3D::WheeledConstraint3D(JPH::PhysicsSystem& physics, JPH::Body& chassis, const WheeledVehicle3D::Options& options) : system(physics) {
    JPH::VehicleConstraintSettings settings = VehicleConstraintBuilder3D::describe(options);
    for (const WheeledVehicle3D::Wheel& wheel : options.wheels) {
        JPH::Ref<JPH::WheelSettingsWV> joltWheel = new JPH::WheelSettingsWV;
        VehicleConstraintBuilder3D::setWheel(*joltWheel, wheel);
        joltWheel->mSteeringAxis = Converter::toJolt(wheel.steeringAxis).Normalized();
        joltWheel->mMaxSteerAngle = wheel.maxSteerAngle;
        joltWheel->mMaxBrakeTorque = wheel.maxBrakeTorque;
        joltWheel->mMaxHandBrakeTorque = wheel.maxHandBrakeTorque;
        settings.mWheels.push_back(joltWheel.GetPtr());
    }

    for (const WheeledVehicle3D::AntiRollBar& bar : options.antiRollBars) {
        JPH::VehicleAntiRollBar joltBar;
        joltBar.mLeftWheel = static_cast<int>(bar.leftWheel);
        joltBar.mRightWheel = static_cast<int>(bar.rightWheel);
        joltBar.mStiffness = bar.stiffness;
        settings.mAntiRollBars.push_back(joltBar);
    }

    JPH::Ref<JPH::WheeledVehicleControllerSettings> controller;
    if (options.lean) {
        JPH::Ref<JPH::MotorcycleControllerSettings> motorcycle = new JPH::MotorcycleControllerSettings;
        motorcycle->mMaxLeanAngle = options.lean->maxAngle;
        motorcycle->mLeanSpringConstant = options.lean->springConstant;
        motorcycle->mLeanSpringDamping = options.lean->springDamping;
        controller = motorcycle.GetPtr();
    } else {
        controller = new JPH::WheeledVehicleControllerSettings;
    }

    VehicleConstraintBuilder3D::setEngine(controller->mEngine, options.engine);
    VehicleConstraintBuilder3D::setGearbox(controller->mTransmission, options.gearbox);

    // The shares of the engine add up to 1 within a rounding, which Jolt needs to the last bit, so each share takes its part of their sum.
    float shares = 0.0F;
    for (const WheeledVehicle3D::Differential& differential : options.differentials) {
        shares += differential.engineTorqueRatio;
    }

    for (const WheeledVehicle3D::Differential& differential : options.differentials) {
        JPH::VehicleDifferentialSettings joltDifferential;
        joltDifferential.mLeftWheel = differential.leftWheel ? static_cast<int>(*differential.leftWheel) : -1;
        joltDifferential.mRightWheel = differential.rightWheel ? static_cast<int>(*differential.rightWheel) : -1;
        joltDifferential.mDifferentialRatio = differential.ratio;
        joltDifferential.mLeftRightSplit = differential.leftRightSplit;
        joltDifferential.mLimitedSlipRatio = differential.limitedSlipRatio;
        joltDifferential.mEngineTorqueRatio = differential.engineTorqueRatio / shares;
        controller->mDifferentials.push_back(joltDifferential);
    }

    controller->mDifferentialLimitedSlipRatio = options.differentialLimitedSlipRatio;
    settings.mController = controller.GetPtr();
    constraint = VehicleConstraintBuilder3D::add(system, chassis, settings);
}

WheeledConstraint3D::~WheeledConstraint3D() {
    VehicleConstraintBuilder3D::remove(system, *constraint);
}

JPH::WheeledVehicleController& WheeledConstraint3D::getController() const {
    return *static_cast<JPH::WheeledVehicleController*>(constraint->GetController());
}

// An input that moves the vehicle wakes the chassis, which a sleeping vehicle would not feel otherwise.
void WheeledConstraint3D::setInput(const WheeledVehicle3D::Input& value) {
    getController().SetDriverInput(value.forward, value.right, value.brake, value.handBrake);
    if (value.forward != 0.0F || value.right != 0.0F || value.brake != 0.0F || value.handBrake != 0.0F) {
        VehicleConstraintBuilder3D::wake(system, *constraint);
    }
}

float WheeledConstraint3D::getEngineRPM() const {
    return getController().GetEngine().GetCurrentRPM();
}

int WheeledConstraint3D::getGear() const {
    return getController().GetTransmission().GetCurrentGear();
}

void WheeledConstraint3D::setGear(int value) {
    getController().GetTransmission().Set(value, 1.0F);
}

// A tire slips along and across its direction, which the wheels of tracks do not report.
VehicleWheelState3D WheeledConstraint3D::getWheel(std::size_t index) const {
    VehicleWheelState3D state = VehicleConstraintBuilder3D::readWheel(*constraint, index);
    const auto& wheel = static_cast<const JPH::WheelWV&>(*constraint->GetWheel(static_cast<JPH::uint>(index)));
    state.longitudinalSlip = wheel.mLongitudinalSlip;
    state.lateralSlip = wheel.mLateralSlip;
    return state;
}

} // namespace haylen::physics3d::jolt
