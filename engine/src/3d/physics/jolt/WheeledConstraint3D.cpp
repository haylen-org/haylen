#include "3d/physics/jolt/WheeledConstraint3D.hpp"

#include <Jolt/Physics/Vehicle/MotorcycleController.h>

#include <algorithm>
#include <cmath>
#include <optional>
#include <vector>

#include "3d/physics/jolt/Converter3D.hpp"
#include "3d/physics/jolt/VehicleConstraintBuilder3D.hpp"

namespace haylen::physics3d::jolt {

WheeledConstraint3D::WheeledConstraint3D(JPH::PhysicsSystem& physics, JPH::Body& chassis, const WheeledVehicle3D::Options& options) : system(physics), tractionControl(options.tractionControl) {
    JPH::VehicleConstraintSettings settings = VehicleConstraintBuilder3D::describe(options);
    for (const WheeledVehicle3D::Wheel& wheel : options.wheels) {
        JPH::Ref<JPH::WheelSettingsWV> joltWheel = new JPH::WheelSettingsWV;
        VehicleConstraintBuilder3D::setWheel(*joltWheel, wheel);
        joltWheel->mSteeringAxis = Converter3D::toJolt(wheel.steeringAxis).Normalized();
        joltWheel->mMaxSteerAngle = wheel.maxSteerAngle;
        joltWheel->mMaxBrakeTorque = wheel.maxBrakeTorque;
        joltWheel->mMaxHandBrakeTorque = wheel.maxHandBrakeTorque;
        setCurve(joltWheel->mLongitudinalFriction, wheel.longitudinalFriction, 1.0F);
        setCurve(joltWheel->mLateralFriction, wheel.lateralFriction, kDegreesPerRadian);
        tires.push_back({.longitudinalPeak = getPeak(wheel.longitudinalFriction), .lateralPeak = getPeak(wheel.lateralFriction)});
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
        const JPH::Ref<JPH::WheeledVehicleControllerSettings> wheeled = new JPH::WheeledVehicleControllerSettings;
        controller = wheeled;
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
        for (const std::optional<std::size_t>& wheel : {differential.leftWheel, differential.rightWheel}) {
            if (wheel) {
                tires[*wheel].driven = true;
            }
        }
    }

    controller->mDifferentialLimitedSlipRatio = options.differentialLimitedSlipRatio;
    settings.mController = controller.GetPtr();
    constraint = VehicleConstraintBuilder3D::add(system, chassis, settings);
    // clang-format off
    constraint->SetCombineFriction([this](JPH::uint wheelIndex, float& longitudinal, float& lateral, const JPH::Body& ground, const JPH::SubShapeID&) {
        combineFriction(wheelIndex, longitudinal, lateral, ground);
    });
    getController().SetTireMaxImpulseCallback([this](JPH::uint wheelIndex, float& longitudinal, float& lateral, float suspensionImpulse, float longitudinalFriction, float lateralFriction, float longitudinalSlip, float, float) {
        limitTire(wheelIndex, longitudinal, lateral, suspensionImpulse, longitudinalFriction, lateralFriction, longitudinalSlip);
    });
    // clang-format on
}

WheeledConstraint3D::~WheeledConstraint3D() {
    VehicleConstraintBuilder3D::remove(system, *constraint);
}

JPH::WheeledVehicleController& WheeledConstraint3D::getController() const {
    return *static_cast<JPH::WheeledVehicleController*>(constraint->GetController());
}

// The slip angles of the curves of Jolt are in degrees.
void WheeledConstraint3D::setCurve(JPH::LinearCurve& target, const std::vector<math::Vec2>& points, float slipScale) {
    target.Clear();
    target.Reserve(static_cast<JPH::uint>(points.size()));
    for (const math::Vec2 point : points) {
        target.AddPoint(point.x * slipScale, point.y);
    }
}

math::Vec2 WheeledConstraint3D::getPeak(const std::vector<math::Vec2>& points) {
    return std::ranges::max(points, {}, &math::Vec2::y);
}

// A tire grips the ground with the geometric mean of its friction and the friction of the ground, and the wheel keeps the friction of the ground for the ellipse of its grip and how far it slips across for the traction control.
void WheeledConstraint3D::combineFriction(JPH::uint wheelIndex, float& longitudinal, float& lateral, const JPH::Body& ground) {
    Tire& tire = tires[wheelIndex];
    tire.ground = ground.GetFriction();
    longitudinal = std::sqrt(longitudinal * tire.ground);
    lateral = std::sqrt(lateral * tire.ground);

    const JPH::Wheel& wheel = *constraint->GetWheel(wheelIndex);
    const JPH::Vec3 velocity = getVelocity(wheel);
    const float speed = std::max(std::abs(velocity.Dot(wheel.GetContactLongitudinal())), kWalk);
    tire.sideways = std::abs(velocity.Dot(wheel.GetContactLateral())) / (speed * std::max(tire.lateralPeak.x, kLeastPeak));
}

// A tire pushes the ground with at most the peak of each of its frictions times its load, and both pushes together stay within the ellipse of those peaks. The solver works the impulse along the wheel out first, so the impulse across the wheel keeps what the impulse along it left of the ellipse.
// The solver turns a wheel that holds exactly with the ground, without the small slip that a real tire takes for its push, so a tire under the slip of its peak pushes with up to that peak, and only a tire that slides past it follows its curve.
void WheeledConstraint3D::limitTire(JPH::uint wheelIndex, float& longitudinal, float& lateral, float suspensionImpulse, float longitudinalFriction, float lateralFriction, float longitudinalSlip) {
    const Tire& tire = tires[wheelIndex];
    const float longitudinalGrip = std::sqrt(tire.longitudinalPeak.y * tire.ground) * suspensionImpulse;
    longitudinal = longitudinalSlip <= tire.longitudinalPeak.x ? longitudinalGrip : longitudinalFriction * suspensionImpulse;
    lateral = lateralFriction * suspensionImpulse;
    if (longitudinalGrip <= 0.0F) {
        return;
    }

    holdPower(wheelIndex, longitudinal, longitudinalGrip);

    const auto& wheel = static_cast<const JPH::WheelWV&>(*constraint->GetWheel(wheelIndex));
    const float used = std::min(std::abs(wheel.GetLongitudinalLambda()) / longitudinalGrip, 1.0F);
    const float lateralGrip = std::sqrt(tire.lateralPeak.y * tire.ground) * suspensionImpulse;
    lateral = std::min(lateral, lateralGrip * std::sqrt(1.0F - used * used));
}

// The traction control takes the turning that the engine gave a driven wheel past what its tire may use, before the solver pushes the ground with it.
// A tire that slips along and across at once holds within a circle whose radius is the slip of its peak, so what a turn takes across leaves the rest for the power, and a share under 1 widens the circle.
void WheeledConstraint3D::holdPower(JPH::uint wheelIndex, float& longitudinal, float grip) {
    const Tire& tire = tires[wheelIndex];
    const JPH::WheeledVehicleController& controller = getController();
    auto& wheel = static_cast<JPH::WheelWV&>(*constraint->GetWheel(wheelIndex));
    if (tractionControl <= 0.0F || !tire.driven || controller.GetForwardInput() == 0.0F || wheel.mBrakeImpulse != 0.0F) {
        return;
    }

    const float direction = controller.GetTransmission().GetCurrentRatio() < 0.0F ? -1.0F : 1.0F;
    const float along = direction * getVelocity(wheel).Dot(wheel.GetContactLongitudinal());
    const float radius = 1.0F / tractionControl;
    const float room = std::sqrt(std::max(radius * radius - tire.sideways * tire.sideways, 0.0F));

    longitudinal = std::min(longitudinal, grip * std::min(room, 1.0F));
    const JPH::WheelSettingsWV& settings = *wheel.GetSettings();
    const float spin = tire.longitudinalPeak.x * room * std::abs(along);
    const float push = std::max(longitudinal - direction * wheel.GetLongitudinalLambda(), 0.0F);
    const float fastest = (along + spin) / settings.mRadius + push * settings.mRadius / settings.mInertia;
    if (direction * wheel.GetAngularVelocity() > fastest) {
        wheel.SetAngularVelocity(direction * fastest);
    }
}

// How fast the chassis moves over the ground where a wheel touches it.
JPH::Vec3 WheeledConstraint3D::getVelocity(const JPH::Wheel& wheel) const {
    return constraint->GetVehicleBody()->GetPointVelocity(wheel.GetContactPosition()) - wheel.GetContactPointVelocity();
}

void WheeledConstraint3D::setInput(const WheeledVehicle3D::Input& value) {
    getController().SetDriverInput(value.forward, value.right, value.brake, value.handBrake);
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

VehicleWheelState3D WheeledConstraint3D::getWheel(std::size_t index) const {
    VehicleWheelState3D state = VehicleConstraintBuilder3D::readWheel(*constraint, index);
    if (state.contact) {
        readSlip(*constraint->GetWheel(static_cast<JPH::uint>(index)), Converter3D::toJolt(state.transform.position), state);
    }

    return state;
}

// Jolt works its slips out before the engine and the ground act on the wheel, so the state reads them again from how the step left the wheel and its ground, on the scales of the friction curves. A slip is a share of the speed over the ground, which tells nothing about a wheel that all but stands, so it counts from a slowest speed on.
void WheeledConstraint3D::readSlip(const JPH::Wheel& wheel, JPH::Vec3Arg center, VehicleWheelState3D& state) const {
    JPH::Vec3 forward;
    JPH::Vec3 up;
    JPH::Vec3 right;
    constraint->GetWheelLocalBasis(&wheel, forward, up, right);

    const JPH::Body& chassis = *constraint->GetVehicleBody();
    const JPH::Vec3 normal = wheel.GetContactNormal();
    const JPH::Vec3 along = normal.Cross(chassis.GetRotation() * right).NormalizedOr(wheel.GetContactLongitudinal());
    const float radius = wheel.GetSettings()->mRadius;
    const JPH::Vec3 moved = chassis.GetPointVelocity(center - normal * radius) - wheel.GetContactPointVelocity();
    const JPH::Vec3 passed = moved - normal * normal.Dot(moved);
    const float rolled = passed.Dot(along);
    const float slid = passed.Dot(along.Cross(normal));

    const float speed = std::max(std::abs(rolled), kSlowestSlip);
    state.longitudinalSlip = std::abs(wheel.GetAngularVelocity() * radius - rolled) / speed;
    state.lateralSlip = math::Math::atan2(std::abs(slid), speed);
}

} // namespace haylen::physics3d::jolt
