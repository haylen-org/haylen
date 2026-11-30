#include "3d/physics/jolt/WheeledConstraint3D.hpp"

#include <Jolt/Physics/Vehicle/MotorcycleController.h>
#include <Jolt/Physics/Vehicle/VehicleCollisionTester.h>

#include "3d/physics/jolt/Converter.hpp"

namespace haylen::physics3d::jolt {

// The wheels cast cylinders down to the ground, which ride over edges more smoothly than rays, with the layer of the chassis, so they find what its mask takes.
WheeledConstraint3D::WheeledConstraint3D(JPH::PhysicsSystem& physics, JPH::Body& chassis, const WheeledVehicle3D::Options& options) : system(physics) {
    JPH::VehicleConstraintSettings settings;
    settings.mUp = Converter::toJolt(options.up);
    settings.mForward = Converter::toJolt(options.forward);
    settings.mMaxPitchRollAngle = options.maxPitchRollAngle;
    for (const WheeledVehicle3D::Wheel& wheel : options.wheels) {
        JPH::Ref<JPH::WheelSettingsWV> joltWheel = new JPH::WheelSettingsWV;
        joltWheel->mPosition = Converter::toJolt(wheel.position);
        joltWheel->mSuspensionDirection = Converter::toJolt(wheel.suspensionDirection).Normalized();
        joltWheel->mSteeringAxis = Converter::toJolt(wheel.steeringAxis).Normalized();
        joltWheel->mWheelUp = Converter::toJolt(wheel.up).Normalized();
        joltWheel->mWheelForward = Converter::toJolt(wheel.forward).Normalized();
        joltWheel->mSuspensionMinLength = wheel.suspensionMinLength;
        joltWheel->mSuspensionMaxLength = wheel.suspensionMaxLength;
        joltWheel->mSuspensionSpring.mFrequency = wheel.suspensionFrequency;
        joltWheel->mSuspensionSpring.mDamping = wheel.suspensionDamping;
        joltWheel->mRadius = wheel.radius;
        joltWheel->mWidth = wheel.width;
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

    controller->mEngine.mMaxTorque = options.engine.maxTorque;
    controller->mEngine.mMinRPM = options.engine.minRPM;
    controller->mEngine.mMaxRPM = options.engine.maxRPM;
    controller->mEngine.mInertia = options.engine.inertia;
    controller->mEngine.mAngularDamping = options.engine.angularDamping;
    const VehicleGearbox3D& gearbox = options.gearbox;
    controller->mTransmission.mMode = gearbox.mode == VehicleGearbox3D::Mode::Automatic ? JPH::ETransmissionMode::Auto : JPH::ETransmissionMode::Manual;
    controller->mTransmission.mGearRatios.assign(gearbox.gearRatios.begin(), gearbox.gearRatios.end());
    controller->mTransmission.mReverseGearRatios.assign(gearbox.reverseGearRatios.begin(), gearbox.reverseGearRatios.end());
    controller->mTransmission.mSwitchTime = gearbox.switchTime;
    controller->mTransmission.mClutchReleaseTime = gearbox.clutchReleaseTime;
    controller->mTransmission.mSwitchLatency = gearbox.switchLatency;
    controller->mTransmission.mShiftUpRPM = gearbox.shiftUpRPM;
    controller->mTransmission.mShiftDownRPM = gearbox.shiftDownRPM;
    controller->mTransmission.mClutchStrength = gearbox.clutchStrength;
    for (const WheeledVehicle3D::Differential& differential : options.differentials) {
        JPH::VehicleDifferentialSettings joltDifferential;
        joltDifferential.mLeftWheel = differential.leftWheel ? static_cast<int>(*differential.leftWheel) : -1;
        joltDifferential.mRightWheel = differential.rightWheel ? static_cast<int>(*differential.rightWheel) : -1;
        joltDifferential.mDifferentialRatio = differential.ratio;
        joltDifferential.mLeftRightSplit = differential.leftRightSplit;
        joltDifferential.mLimitedSlipRatio = differential.limitedSlipRatio;
        joltDifferential.mEngineTorqueRatio = differential.engineTorqueRatio;
        controller->mDifferentials.push_back(joltDifferential);
    }

    controller->mDifferentialLimitedSlipRatio = options.differentialLimitedSlipRatio;
    settings.mController = controller.GetPtr();
    constraint = new JPH::VehicleConstraint(chassis, settings);
    constraint->SetVehicleCollisionTester(new JPH::VehicleCollisionTesterCastCylinder(chassis.GetObjectLayer()));
    system.AddConstraint(constraint);
    system.AddStepListener(constraint);
}

WheeledConstraint3D::~WheeledConstraint3D() {
    system.RemoveStepListener(constraint);
    system.RemoveConstraint(constraint);
}

JPH::WheeledVehicleController& WheeledConstraint3D::getController() const {
    return *static_cast<JPH::WheeledVehicleController*>(constraint->GetController());
}

// An input that moves the vehicle wakes the chassis, which a sleeping vehicle would not feel otherwise.
void WheeledConstraint3D::setInput(const WheeledVehicle3D::Input& value) {
    getController().SetDriverInput(value.forward, value.right, value.brake, value.handBrake);
    if (value.forward != 0.0F || value.right != 0.0F || value.brake != 0.0F || value.handBrake != 0.0F) {
        system.GetBodyInterfaceNoLock().ActivateBody(constraint->GetVehicleBody()->GetID());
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

// The model of a wheel has its axle along x and its up along y.
VehicleWheelState3D WheeledConstraint3D::getWheel(std::size_t index) const {
    const auto wheelIndex = static_cast<JPH::uint>(index);
    const auto& wheel = static_cast<const JPH::WheelWV&>(*constraint->GetWheel(wheelIndex));
    const JPH::RMat44 transform = constraint->GetWheelWorldTransform(wheelIndex, JPH::Vec3::sAxisX(), JPH::Vec3::sAxisY());
    VehicleWheelState3D state{.transform = {.position = Converter::fromJolt(transform.GetTranslation()), .rotation = Converter::fromJolt(transform.GetQuaternion())}};
    state.contact = wheel.HasContact();
    if (state.contact) {
        state.groundId = wheel.GetContactBodyID().GetIndexAndSequenceNumber();
        state.contactPoint = Converter::fromJolt(wheel.GetContactPosition());
        state.contactNormal = Converter::fromJolt(wheel.GetContactNormal());
    }

    state.suspensionLength = wheel.GetSuspensionLength();
    state.angularVelocity = wheel.GetAngularVelocity();
    state.steerAngle = wheel.GetSteerAngle();
    state.longitudinalSlip = wheel.mLongitudinalSlip;
    state.lateralSlip = wheel.mLateralSlip;
    return state;
}

} // namespace haylen::physics3d::jolt
