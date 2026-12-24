#include "3d/physics/jolt/Joints.hpp"

#include <Jolt/Physics/Body/Body.h>
#include <Jolt/Physics/Body/BodyLockInterface.h>
#include <Jolt/Physics/Constraints/ConeConstraint.h>
#include <Jolt/Physics/Constraints/DistanceConstraint.h>
#include <Jolt/Physics/Constraints/FixedConstraint.h>
#include <Jolt/Physics/Constraints/GearConstraint.h>
#include <Jolt/Physics/Constraints/HingeConstraint.h>
#include <Jolt/Physics/Constraints/PathConstraint.h>
#include <Jolt/Physics/Constraints/PathConstraintPathHermite.h>
#include <Jolt/Physics/Constraints/PointConstraint.h>
#include <Jolt/Physics/Constraints/PulleyConstraint.h>
#include <Jolt/Physics/Constraints/RackAndPinionConstraint.h>
#include <Jolt/Physics/Constraints/SixDOFConstraint.h>
#include <Jolt/Physics/Constraints/SliderConstraint.h>
#include <Jolt/Physics/Constraints/SwingTwistConstraint.h>

#include <algorithm>
#include <cfloat>
#include <cmath>
#include <limits>

#include "3d/physics/jolt/Converter.hpp"
#include "3d/physics/jolt/MotorAim3D.hpp"
#include "haylen/math/Math.hpp"

namespace haylen::physics3d::jolt {

JPH::SpringSettings Joints::toJolt(const Joint::Spring& value) noexcept {
    switch (value.mode) {
    case Joint::SpringMode::Stiffness:
        return {JPH::ESpringMode::StiffnessAndDamping, value.stiffness, value.damping};
    case Joint::SpringMode::Acceleration:
        return {JPH::ESpringMode::MassNormalizedStiffnessAndDamping, value.stiffness, value.damping};
    case Joint::SpringMode::Frequency:
        break;
    }

    return {JPH::ESpringMode::FrequencyAndDamping, value.frequency, value.damping};
}

JPH::MotorSettings Joints::toJolt(const Joint::Motor& value) noexcept {
    JPH::MotorSettings settings;
    settings.mSpringSettings = toJolt(value.spring);
    settings.SetForceLimit(value.maxForce);
    settings.SetTorqueLimit(value.maxTorque);
    return settings;
}

JPH::EMotorState Joints::toJolt(Joint::MotorState value) noexcept {
    switch (value) {
    case Joint::MotorState::Velocity:
        return JPH::EMotorState::Velocity;
    case Joint::MotorState::Position:
        return JPH::EMotorState::PositionAndVelocity;
    case Joint::MotorState::Off:
        break;
    }

    return JPH::EMotorState::Off;
}

JPH::EPathRotationConstraintType Joints::toJolt(Joint::PathRotation value) noexcept {
    switch (value) {
    case Joint::PathRotation::AroundTangent:
        return JPH::EPathRotationConstraintType::ConstrainAroundTangent;
    case Joint::PathRotation::AroundNormal:
        return JPH::EPathRotationConstraintType::ConstrainAroundNormal;
    case Joint::PathRotation::AroundBinormal:
        return JPH::EPathRotationConstraintType::ConstrainAroundBinormal;
    case Joint::PathRotation::WithPath:
        return JPH::EPathRotationConstraintType::ConstrainToPath;
    case Joint::PathRotation::Fixed:
        return JPH::EPathRotationConstraintType::FullyConstrained;
    case Joint::PathRotation::Free:
        break;
    }

    return JPH::EPathRotationConstraintType::Free;
}

const Joints::Record& Joints::getRecord(JointId id) const {
    return records[indexOf(id)];
}

Joints::Record& Joints::getRecord(JointId id) {
    return records[indexOf(id)];
}

JPH::Body& Joints::getBody(std::optional<BodyId> id) const {
    if (!id) {
        return JPH::Body::sFixedToWorld;
    }

    return *system.GetBodyLockInterfaceNoLock().TryGetBody(Converter::toJoltBody(*id));
}

bool Joints::isValid(JointId id) const noexcept {
    const JointId place = id & kIndexMask;
    if (place == 0 || place > records.size()) {
        return false;
    }

    const Record& record = records[indexOf(id)];
    return record.constraint != nullptr && record.generation == static_cast<std::uint32_t>(id >> kIndexBits);
}

void Joints::collect(std::vector<JointId>& ids) const {
    ids.clear();
    for (std::size_t index = 0; index < records.size(); ++index) {
        if (records[index].constraint != nullptr) {
            ids.push_back(idOf(index));
        }
    }
}

// The spline is sampled into a path of Hermite curves in the space of the first body, with tangents from the samples around each one and normals that turn as little as the path does from one sample to the next.
JPH::Ref<JPH::PathConstraintPath> Joints::makePath(const math::Spline3D& spline, const JPH::Body& first) {
    const std::size_t count = std::clamp<std::size_t>(spline.getSegmentCount() * kSamplesPerSegment, kMinPathSamples, kMaxPathSamples);
    const bool closed = spline.isClosed();
    std::vector<JPH::Vec3> points;
    points.reserve(count);
    const JPH::RMat44 toBody = first.GetWorldTransform().InversedRotationTranslation();
    for (std::size_t index = 0; index < count; ++index) {
        const float t = static_cast<float>(index) / static_cast<float>(closed ? count : count - 1);
        points.push_back(toBody * Converter::toJolt(spline.getPoint(t)));
    }

    JPH::Ref<JPH::PathConstraintPathHermite> path = new JPH::PathConstraintPathHermite();
    path->SetIsLooping(closed);
    JPH::Vec3 normal = JPH::Vec3::sZero();
    for (std::size_t index = 0; index < count; ++index) {
        const JPH::Vec3 before = points[index == 0 ? (closed ? count - 1 : 0) : index - 1];
        const JPH::Vec3 after = points[index + 1 == count ? (closed ? 0 : count - 1) : index + 1];
        const float span = closed || (index > 0 && index + 1 < count) ? 0.5F : 1.0F;
        const JPH::Vec3 tangent = (after - before) * span;
        const JPH::Vec3 direction = tangent.NormalizedOr(JPH::Vec3::sAxisX());
        normal = index == 0 ? direction.GetNormalizedPerpendicular() : (normal - direction * normal.Dot(direction)).NormalizedOr(direction.GetNormalizedPerpendicular());
        path->AddPoint(points[index], tangent, normal);
    }

    return path.GetPtr();
}

Joints::JointId Joints::create(Joint::Type type, BodyId firstId, std::optional<BodyId> secondId, const Joint::Options& options) {
    // Jolt measures the second body against the first, so a joint to the world takes the world as its first body and moves the body of the app against it, and each point goes with its body: the point of the body of the app to the second body of Jolt and the point in the world to the first.
    JPH::Body& first = secondId ? getBody(firstId) : JPH::Body::sFixedToWorld;
    JPH::Body& second = secondId ? getBody(secondId) : getBody(firstId);
    const JPH::RVec3 bodyPoint = Converter::toJolt(options.point);
    const JPH::RVec3 otherPoint = Converter::toJolt(options.secondPoint.value_or(options.point));
    const JPH::RVec3 point = secondId ? bodyPoint : otherPoint;
    const JPH::RVec3 secondPoint = secondId ? otherPoint : bodyPoint;
    const JPH::Vec3 axis = Converter::toJolt(options.axis).Normalized();
    const JPH::Vec3 normal = Converter::toJolt(options.normal).Normalized();
    JPH::Ref<JPH::TwoBodyConstraint> constraint;
    std::array<JPH::Ref<JPH::TwoBodyConstraint>, 2> parts{};
    float pathStart = 0.0F;

    // clang-format off
    switch (type) {
    case Joint::Type::Fixed: {
        JPH::FixedConstraintSettings settings;
        settings.mPoint1 = point;
        settings.mPoint2 = point;
        constraint = settings.Create(first, second);
        break;
    }
    case Joint::Type::Point: {
        JPH::PointConstraintSettings settings;
        settings.mPoint1 = point;
        settings.mPoint2 = secondPoint;
        constraint = settings.Create(first, second);
        break;
    }
    case Joint::Type::Distance: {
        JPH::DistanceConstraintSettings settings;
        settings.mPoint1 = point;
        settings.mPoint2 = secondPoint;
        settings.mMinDistance = options.lower.value_or(-1.0F);
        settings.mMaxDistance = options.upper.value_or(-1.0F);
        settings.mLimitsSpringSettings = toJolt(options.limitSpring);
        constraint = settings.Create(first, second);
        break;
    }
    case Joint::Type::Hinge: {
        JPH::HingeConstraintSettings settings;
        settings.mPoint1 = point;
        settings.mPoint2 = secondPoint;
        settings.mHingeAxis1 = settings.mHingeAxis2 = axis;
        settings.mNormalAxis1 = settings.mNormalAxis2 = normal;
        settings.mLimitsSpringSettings = toJolt(options.limitSpring);
        settings.mMaxFrictionTorque = options.friction;
        settings.mMotorSettings = toJolt(options.motor);
        JPH::Ref<JPH::HingeConstraint> hinge = static_cast<JPH::HingeConstraint*>(settings.Create(first, second));
        hinge->SetLimits(options.lower.value_or(-JPH::JPH_PI), options.upper.value_or(JPH::JPH_PI));
        constraint = hinge;
        break;
    }
    case Joint::Type::Slider: {
        JPH::SliderConstraintSettings settings;
        settings.mPoint1 = point;
        settings.mPoint2 = secondPoint;
        settings.mSliderAxis1 = settings.mSliderAxis2 = axis;
        settings.mNormalAxis1 = settings.mNormalAxis2 = normal;
        settings.mLimitsSpringSettings = toJolt(options.limitSpring);
        settings.mMaxFrictionForce = options.friction;
        settings.mMotorSettings = toJolt(options.motor);
        JPH::Ref<JPH::SliderConstraint> slider = static_cast<JPH::SliderConstraint*>(settings.Create(first, second));
        slider->SetLimits(options.lower.value_or(-FLT_MAX), options.upper.value_or(FLT_MAX));
        constraint = slider;
        break;
    }
    case Joint::Type::Cone: {
        JPH::ConeConstraintSettings settings;
        settings.mPoint1 = point;
        settings.mPoint2 = secondPoint;
        settings.mTwistAxis1 = settings.mTwistAxis2 = axis;
        settings.mHalfConeAngle = options.halfConeAngle;
        constraint = settings.Create(first, second);
        break;
    }
    case Joint::Type::SwingTwist: {
        JPH::SwingTwistConstraintSettings settings;
        settings.mPosition1 = point;
        settings.mPosition2 = secondPoint;
        settings.mTwistAxis1 = settings.mTwistAxis2 = axis;
        settings.mPlaneAxis1 = settings.mPlaneAxis2 = normal;
        settings.mNormalHalfConeAngle = options.halfConeAngle;
        settings.mPlaneHalfConeAngle = options.planeHalfConeAngle;
        settings.mTwistMinAngle = options.lower.value_or(-JPH::JPH_PI);
        settings.mTwistMaxAngle = options.upper.value_or(JPH::JPH_PI);
        settings.mMaxFrictionTorque = options.friction;
        settings.mTwistMotorSettings = toJolt(options.motor);
        settings.mSwingMotorSettings = toJolt(options.swingMotor);
        constraint = settings.Create(first, second);
        break;
    }
    case Joint::Type::SixDof: {
        JPH::SixDOFConstraintSettings settings;
        settings.mPosition1 = point;
        settings.mPosition2 = secondPoint;
        settings.mAxisX1 = settings.mAxisX2 = axis;
        settings.mAxisY1 = settings.mAxisY2 = normal;
        for (std::size_t index = 0; index < options.axes.size(); ++index) {
            const auto joltAxis = static_cast<JPH::SixDOFConstraintSettings::EAxis>(index);
            const Joint::AxisSettings& each = options.axes[index];
            if (each.mode == Joint::AxisMode::Fixed) {
                settings.MakeFixedAxis(joltAxis);
            } else if (each.mode == Joint::AxisMode::Limited) {
                settings.SetLimitedAxis(joltAxis, each.lower, each.upper);
            }

            if (index < static_cast<std::size_t>(JPH::SixDOFConstraintSettings::EAxis::NumTranslation)) {
                settings.mLimitsSpringSettings[index] = toJolt(each.limitSpring);
            }

            settings.mMaxFriction[index] = each.friction;
            settings.mMotorSettings[index] = toJolt(each.motor);
        }

        constraint = settings.Create(first, second);
        break;
    }
    case Joint::Type::Path: {
        JPH::PathConstraintSettings settings;
        settings.mPath = makePath(*options.path, first);
        settings.mPathFraction = options.pathFraction * settings.mPath->GetPathMaxFraction();
        pathStart = settings.mPathFraction;
        settings.mRotationConstraintType = toJolt(options.pathRotation);
        settings.mMaxFrictionForce = options.friction;
        settings.mPositionMotorSettings = toJolt(options.motor);
        constraint = settings.Create(first, second);
        break;
    }
    case Joint::Type::Gear: {
        JPH::GearConstraintSettings settings;
        settings.mHingeAxis1 = axis;
        settings.mHingeAxis2 = Converter::toJolt(options.secondAxis).Normalized();
        settings.mRatio = options.ratio;
        JPH::Ref<JPH::GearConstraint> gear = dynamic_cast<JPH::GearConstraint*>(settings.Create(first, second));
        parts = {getRecord(options.joints[0].getId()).constraint, getRecord(options.joints[1].getId()).constraint};
        gear->SetConstraints(parts[0], parts[1]);
        constraint = gear.GetPtr();
        break;
    }
    case Joint::Type::RackAndPinion: {
        JPH::RackAndPinionConstraintSettings settings;
        settings.mHingeAxis = axis;
        settings.mSliderAxis = Converter::toJolt(options.secondAxis).Normalized();
        settings.mRatio = options.ratio;
        JPH::Ref<JPH::RackAndPinionConstraint> rack = dynamic_cast<JPH::RackAndPinionConstraint*>(settings.Create(first, second));
        parts = {getRecord(options.joints[0].getId()).constraint, getRecord(options.joints[1].getId()).constraint};
        rack->SetConstraints(parts[0], parts[1]);
        constraint = rack.GetPtr();
        break;
    }
    case Joint::Type::Pulley: {
        JPH::PulleyConstraintSettings settings;
        settings.mBodyPoint1 = point;
        settings.mBodyPoint2 = secondPoint;
        settings.mFixedPoint1 = Converter::toJolt(options.fixedPoint);
        settings.mFixedPoint2 = Converter::toJolt(options.secondFixedPoint);
        settings.mRatio = options.ratio;
        settings.mMinLength = options.lower.value_or(0.0F);
        settings.mMaxLength = options.upper.value_or(-1.0F);
        constraint = settings.Create(first, second);
        break;
    }
    }
    // clang-format on

    constraint->SetConstraintPriority(static_cast<JPH::uint32>(options.priority));
    constraint->SetNumVelocityStepsOverride(static_cast<JPH::uint>(options.velocitySteps));
    constraint->SetNumPositionStepsOverride(static_cast<JPH::uint>(options.positionSteps));
    constraint->SetEnabled(options.enabled);

    std::size_t index = records.size();
    if (!freeSlots.empty()) {
        index = freeSlots.back();
        freeSlots.pop_back();
    } else {
        records.emplace_back();
    }

    Record& record = records[index];
    record.constraint = constraint;
    record.type = type;
    record.first = firstId;
    record.second = secondId;
    record.collideConnected = options.collideConnected;
    record.main = options.motor;
    record.swing = options.swingMotor;
    record.axes = options.axes;
    record.limitSpring = options.limitSpring;
    record.targetRotation = options.targetRotation;
    record.targetAngularVelocity = options.targetAngularVelocity;
    record.ratio = options.ratio;
    record.parts = parts;
    record.pathRotation = options.pathRotation;
    record.pathStart = pathStart;
    const JointId id = idOf(index);
    for (const Joint::MotorSlot slot : {Joint::MotorSlot::Main, Joint::MotorSlot::Swing, Joint::MotorSlot::X, Joint::MotorSlot::Y, Joint::MotorSlot::Z, Joint::MotorSlot::RotationX, Joint::MotorSlot::RotationY, Joint::MotorSlot::RotationZ}) {
        applyMotor(record, slot);
    }

    system.AddConstraint(constraint);
    if (secondId && !options.collideConnected) {
        contacts.addPair(firstId, *secondId);
    }

    wake(record);
    return id;
}

// Jolt steps a body that wakes outside the simulation as if it were in it, so a body that is not enabled stays asleep.
void Joints::wake(const Record& record) const {
    for (const std::optional<BodyId> id : {std::optional(record.first), record.second}) {
        if (id && getBody(id).IsInBroadPhase()) {
            system.GetBodyInterfaceNoLock().ActivateBody(Converter::toJoltBody(*id));
        }
    }
}

void Joints::wakeBodiesOf(BodyId body) const {
    for (const Record& record : records) {
        if (record.constraint != nullptr && (record.first == body || record.second == body)) {
            wake(record);
        }
    }
}

// The bodies of a joint wake as it goes, so a body that a joint held up while it slept falls instead of hanging where the joint left it. A gear or a rack and pinion reads the bodies of the joints it follows in every step, so it goes with the first of them.
void Joints::destroy(JointId id) {
    Record& record = getRecord(id);
    const JPH::Ref<JPH::TwoBodyConstraint> gone = record.constraint;
    wake(record);
    system.RemoveConstraint(record.constraint);
    if (record.second && !record.collideConnected) {
        contacts.removePair(record.first, *record.second);
    }

    const std::uint32_t generation = record.generation + 1;
    record = {};
    record.generation = generation;
    freeSlots.push_back(indexOf(id));
    for (std::size_t index = 0; index < records.size(); ++index) {
        if (std::ranges::find(records[index].parts, gone) != records[index].parts.end()) {
            destroy(idOf(index));
        }
    }
}

void Joints::destroyJointsOf(BodyId body) {
    for (std::size_t index = 0; index < records.size(); ++index) {
        const Record& record = records[index];
        if (record.constraint != nullptr && (record.first == body || record.second == body)) {
            destroy(idOf(index));
        }
    }
}

Joint::Type Joints::getType(JointId id) const {
    return getRecord(id).type;
}

std::pair<Joints::BodyId, std::optional<Joints::BodyId>> Joints::getBodies(JointId id) const {
    const Record& record = getRecord(id);
    return {record.first, record.second};
}

bool Joints::isEnabled(JointId id) const {
    return getRecord(id).constraint->GetEnabled();
}

void Joints::setEnabled(JointId id, bool value) {
    const Record& record = getRecord(id);
    if (record.constraint->GetEnabled() == value) {
        return;
    }

    record.constraint->SetEnabled(value);
    wake(record);
}

// The world is no body, so it always holds its end of a joint.
bool Joints::isHolding(const Record& record) const {
    const auto takesPart = [this](std::optional<BodyId> id) { return !id || getBody(id).IsInBroadPhase(); };
    return record.constraint->GetEnabled() && takesPart(record.first) && takesPart(record.second);
}

int Joints::getPriority(JointId id) const {
    return static_cast<int>(getRecord(id).constraint->GetConstraintPriority());
}

void Joints::setPriority(JointId id, int value) {
    getRecord(id).constraint->SetConstraintPriority(static_cast<JPH::uint32>(value));
}

// The solver hands each part of a constraint an impulse in the last collision step, so the force is the size of the impulses that hold the bodies in place over the time of that step, and the torque the size of those that hold their rotation. A joint that the articulations solved instead has the load that they held it with.
Joint::Load Joints::getLoad(JointId id, float subStep) const {
    const Record& record = getRecord(id);
    if (record.solvedLoad) {
        return {.force = record.solvedLoad->force.getLength(), .torque = record.solvedLoad->torque.getLength()};
    }

    if (subStep <= 0.0F) {
        return {};
    }

    const JPH::TwoBodyConstraint& constraint = *record.constraint;
    float force = 0.0F;
    float torque = 0.0F;
    switch (record.type) {
    case Joint::Type::Fixed: {
        const auto& fixed = dynamic_cast<const JPH::FixedConstraint&>(constraint);
        force = fixed.GetTotalLambdaPosition().Length();
        torque = fixed.GetTotalLambdaRotation().Length();
        break;
    }
    case Joint::Type::Point:
        force = dynamic_cast<const JPH::PointConstraint&>(constraint).GetTotalLambdaPosition().Length();
        break;
    case Joint::Type::Distance:
        force = std::abs(dynamic_cast<const JPH::DistanceConstraint&>(constraint).GetTotalLambdaPosition());
        break;
    case Joint::Type::Hinge: {
        const auto& hinge = dynamic_cast<const JPH::HingeConstraint&>(constraint);
        const JPH::Vector<2> rotation = hinge.GetTotalLambdaRotation();
        const float around = hinge.GetTotalLambdaRotationLimits() + hinge.GetTotalLambdaMotor();
        force = hinge.GetTotalLambdaPosition().Length();
        torque = std::sqrt(rotation[0] * rotation[0] + rotation[1] * rotation[1] + around * around);
        break;
    }
    case Joint::Type::Slider: {
        const auto& slider = dynamic_cast<const JPH::SliderConstraint&>(constraint);
        const JPH::Vector<2> position = slider.GetTotalLambdaPosition();
        const float along = slider.GetTotalLambdaPositionLimits() + slider.GetTotalLambdaMotor();
        force = std::sqrt(position[0] * position[0] + position[1] * position[1] + along * along);
        torque = slider.GetTotalLambdaRotation().Length();
        break;
    }
    case Joint::Type::Cone: {
        const auto& cone = dynamic_cast<const JPH::ConeConstraint&>(constraint);
        force = cone.GetTotalLambdaPosition().Length();
        torque = std::abs(cone.GetTotalLambdaRotation());
        break;
    }
    case Joint::Type::SwingTwist: {
        const auto& swing = dynamic_cast<const JPH::SwingTwistConstraint&>(constraint);
        const JPH::Vec3 turn(swing.GetTotalLambdaTwist(), swing.GetTotalLambdaSwingY(), swing.GetTotalLambdaSwingZ());
        force = swing.GetTotalLambdaPosition().Length();
        torque = (turn + swing.GetTotalLambdaMotor()).Length();
        break;
    }
    case Joint::Type::SixDof: {
        const auto& six = dynamic_cast<const JPH::SixDOFConstraint&>(constraint);
        force = (six.GetTotalLambdaPosition() + six.GetTotalLambdaMotorTranslation()).Length();
        torque = (six.GetTotalLambdaRotation() + six.GetTotalLambdaMotorRotation()).Length();
        break;
    }
    case Joint::Type::Path: {
        const auto& path = dynamic_cast<const JPH::PathConstraint&>(constraint);
        const JPH::Vector<2> position = path.GetTotalLambdaPosition();
        const float along = path.GetTotalLambdaPositionLimits() + path.GetTotalLambdaMotor();
        const JPH::Vector<2> hinge = path.GetTotalLambdaRotationHinge();
        force = std::sqrt(position[0] * position[0] + position[1] * position[1] + along * along);
        torque = std::sqrt(hinge[0] * hinge[0] + hinge[1] * hinge[1]) + path.GetTotalLambdaRotation().Length();
        break;
    }
    case Joint::Type::Gear:
        torque = std::abs(dynamic_cast<const JPH::GearConstraint&>(constraint).GetTotalLambda());
        break;
    case Joint::Type::RackAndPinion:
        torque = std::abs(dynamic_cast<const JPH::RackAndPinionConstraint&>(constraint).GetTotalLambda());
        break;
    case Joint::Type::Pulley:
        force = std::abs(dynamic_cast<const JPH::PulleyConstraint&>(constraint).GetTotalLambdaPosition());
        break;
    }

    return {.force = force / subStep, .torque = torque / subStep};
}

float Joints::getLimit(const Record& record, bool lower) {
    const JPH::TwoBodyConstraint& constraint = *record.constraint;
    switch (record.type) {
    case Joint::Type::Hinge: {
        const auto& hinge = dynamic_cast<const JPH::HingeConstraint&>(constraint);
        return lower ? hinge.GetLimitsMin() : hinge.GetLimitsMax();
    }
    case Joint::Type::Slider: {
        const auto& slider = dynamic_cast<const JPH::SliderConstraint&>(constraint);
        return lower ? slider.GetLimitsMin() : slider.GetLimitsMax();
    }
    case Joint::Type::Distance: {
        const auto& distance = dynamic_cast<const JPH::DistanceConstraint&>(constraint);
        return lower ? distance.GetMinDistance() : distance.GetMaxDistance();
    }
    case Joint::Type::SwingTwist: {
        const auto& swing = dynamic_cast<const JPH::SwingTwistConstraint&>(constraint);
        return lower ? swing.GetTwistMinAngle() : swing.GetTwistMaxAngle();
    }
    default:
        break;
    }

    const auto& pulley = dynamic_cast<const JPH::PulleyConstraint&>(constraint);
    return lower ? pulley.GetMinLength() : pulley.GetMaxLength();
}

float Joints::getFriction(const Record& record) {
    const JPH::TwoBodyConstraint& constraint = *record.constraint;
    switch (record.type) {
    case Joint::Type::Hinge:
        return dynamic_cast<const JPH::HingeConstraint&>(constraint).GetMaxFrictionTorque();
    case Joint::Type::Slider:
        return dynamic_cast<const JPH::SliderConstraint&>(constraint).GetMaxFrictionForce();
    case Joint::Type::SwingTwist:
        return dynamic_cast<const JPH::SwingTwistConstraint&>(constraint).GetMaxFrictionTorque();
    default:
        break;
    }

    return dynamic_cast<const JPH::PathConstraint&>(constraint).GetMaxFrictionForce();
}

float Joints::getValue(JointId id, Joint::Value which) const {
    const Record& record = getRecord(id);
    const JPH::TwoBodyConstraint& constraint = *record.constraint;
    switch (which) {
    case Joint::Value::Lower:
        return getLimit(record, true);
    case Joint::Value::Upper:
        return getLimit(record, false);
    case Joint::Value::Friction:
        return getFriction(record);
    case Joint::Value::HalfConeAngle:
        if (record.type == Joint::Type::Cone) {
            return math::Math::acos(std::clamp(dynamic_cast<const JPH::ConeConstraint&>(constraint).GetCosHalfConeAngle(), -1.0F, 1.0F));
        }

        return dynamic_cast<const JPH::SwingTwistConstraint&>(constraint).GetNormalHalfConeAngle();
    case Joint::Value::PlaneHalfConeAngle:
        return dynamic_cast<const JPH::SwingTwistConstraint&>(constraint).GetPlaneHalfConeAngle();
    case Joint::Value::Ratio:
        return record.ratio;
    case Joint::Value::Angle:
        return dynamic_cast<const JPH::HingeConstraint&>(constraint).GetCurrentAngle();
    case Joint::Value::Position:
        return dynamic_cast<const JPH::SliderConstraint&>(constraint).GetCurrentPosition();
    case Joint::Value::Length: {
        const JPH::RVec3 first = constraint.GetBody1()->GetCenterOfMassTransform() * constraint.GetConstraintToBody1Matrix().GetTranslation();
        const JPH::RVec3 second = constraint.GetBody2()->GetCenterOfMassTransform() * constraint.GetConstraintToBody2Matrix().GetTranslation();
        return JPH::Vec3(second - first).Length();
    }
    case Joint::Value::Fraction:
        break;
    }

    const auto& path = dynamic_cast<const JPH::PathConstraint&>(constraint);
    return path.GetPathFraction() / path.GetPath()->GetPathMaxFraction();
}

void Joints::setValue(JointId id, Joint::Value which, float value) {
    Record& record = getRecord(id);
    JPH::TwoBodyConstraint& constraint = *record.constraint;
    switch (which) {
    case Joint::Value::Friction:
        if (record.type == Joint::Type::Hinge) {
            dynamic_cast<JPH::HingeConstraint&>(constraint).SetMaxFrictionTorque(value);
        } else if (record.type == Joint::Type::Slider) {
            dynamic_cast<JPH::SliderConstraint&>(constraint).SetMaxFrictionForce(value);
        } else if (record.type == Joint::Type::SwingTwist) {
            dynamic_cast<JPH::SwingTwistConstraint&>(constraint).SetMaxFrictionTorque(value);
        } else {
            dynamic_cast<JPH::PathConstraint&>(constraint).SetMaxFrictionForce(value);
        }

        break;
    case Joint::Value::HalfConeAngle:
        if (record.type == Joint::Type::Cone) {
            dynamic_cast<JPH::ConeConstraint&>(constraint).SetHalfConeAngle(value);
        } else {
            dynamic_cast<JPH::SwingTwistConstraint&>(constraint).SetNormalHalfConeAngle(value);
        }

        break;
    case Joint::Value::PlaneHalfConeAngle:
        dynamic_cast<JPH::SwingTwistConstraint&>(constraint).SetPlaneHalfConeAngle(value);
        break;
    default:
        return;
    }

    if (which != Joint::Value::Friction) {
        applyMotor(record, Joint::MotorSlot::Main);
    }

    wake(record);
}

// Jolt keeps the target of a motor within the limits that the joint has when the target comes, so new limits set it again.
void Joints::setLimits(JointId id, float lower, float upper) {
    Record& record = getRecord(id);
    JPH::TwoBodyConstraint& constraint = *record.constraint;
    switch (record.type) {
    case Joint::Type::Hinge:
        dynamic_cast<JPH::HingeConstraint&>(constraint).SetLimits(lower, upper);
        break;
    case Joint::Type::Slider:
        dynamic_cast<JPH::SliderConstraint&>(constraint).SetLimits(lower, upper);
        break;
    case Joint::Type::Distance:
        dynamic_cast<JPH::DistanceConstraint&>(constraint).SetDistance(lower, upper);
        break;
    case Joint::Type::SwingTwist: {
        auto& swing = dynamic_cast<JPH::SwingTwistConstraint&>(constraint);
        swing.SetTwistMinAngle(lower);
        swing.SetTwistMaxAngle(upper);
        break;
    }
    default:
        dynamic_cast<JPH::PulleyConstraint&>(constraint).SetLength(lower, upper);
        break;
    }

    applyMotor(record, Joint::MotorSlot::Main);
    wake(record);
}

// The id of a joint holds its place plus one in its low half and the generation of the place in its high half, as a handle of the plugin contract does, so no id of a joint is 0.
Joints::JointId Joints::idOf(std::size_t index) const noexcept {
    return (static_cast<JointId>(records[index].generation) << kIndexBits) | static_cast<JointId>(index + 1);
}

std::size_t Joints::indexOf(JointId id) noexcept {
    return static_cast<std::size_t>((id & kIndexMask) - 1);
}

// Jolt holds the body of a joint to the world as its second body, against the world as its first.
void Joints::readRows(BodyId body, std::vector<Simulation::JointRow>& rows) const {
    rows.clear();
    for (std::size_t index = 0; index < records.size(); ++index) {
        const Record& record = records[index];
        if (record.constraint == nullptr || !isHolding(record)) {
            continue;
        }

        const std::optional<BodyId> first = record.second ? std::optional<BodyId>(record.first) : std::nullopt;
        const BodyId second = record.second.value_or(record.first);
        const bool onSecond = second == body;
        if (first != body && !onSecond) {
            continue;
        }

        const std::optional<BodyId> other = onSecond ? first : std::optional<BodyId>(second);
        JointRows3D reader(idOf(index), *record.constraint, getBody(first), getBody(second), onSecond, other, rows);
        addRows(record, reader);
    }
}

void Joints::markSolved(JointId id, const Simulation::Forces& load) {
    Record& record = getRecord(id);
    if (!record.solvedNext) {
        record.solvedNext = true;
        record.solvedLoad = load;
        return;
    }

    record.solvedLoad->force += load.force;
    record.solvedLoad->torque += load.torque;
}

// A joint that holds nothing in the step forgets the impulses of the last one, so it has no load and starts from none once it holds its bodies again.
void Joints::beginStep(float seconds) {
    for (Record& record : records) {
        if (record.constraint == nullptr) {
            continue;
        }

        const bool holding = isHolding(record);
        if (!holding) {
            record.solvedNext = false;
            record.constraint->ResetWarmStart();
        }

        if (!record.solvedNext) {
            record.solvedLoad.reset();
        }

        record.leftOut = record.constraint->GetEnabled() && (record.solvedNext || !holding);
        if (record.leftOut) {
            record.constraint->SetEnabled(false);
        } else if (seconds > 0.0F) {
            aimMotors(record, seconds);
        }
    }
}

void Joints::endStep() {
    for (Record& record : records) {
        if (record.leftOut) {
            record.constraint->SetEnabled(true);
            record.leftOut = false;
            record.solvedNext = false;
        }
    }
}

void Joints::saveMotors(JPH::StreamOut& stream) const {
    for (const Record& record : records) {
        if (record.constraint == nullptr) {
            continue;
        }

        write(stream, record.main);
        write(stream, record.swing);
        for (const Joint::AxisSettings& axis : record.axes) {
            write(stream, axis.motor);
        }

        stream.Write(Converter::toJolt(record.targetRotation));
        stream.Write(Converter::toJolt(record.targetAngularVelocity));
    }
}

// Jolt restored the states and targets that the constraints drove at, and holds no force and no spring of a motor in its state.
void Joints::restoreMotors(JPH::StreamIn& stream) {
    for (Record& record : records) {
        if (record.constraint == nullptr) {
            continue;
        }

        read(stream, record.main);
        read(stream, record.swing);
        for (Joint::AxisSettings& axis : record.axes) {
            read(stream, axis.motor);
        }

        JPH::Quat rotation = JPH::Quat::sIdentity();
        JPH::Vec3 velocity = JPH::Vec3::sZero();
        stream.Read(rotation);
        stream.Read(velocity);
        record.targetRotation = Converter::fromJolt(rotation);
        record.targetAngularVelocity = Converter::fromJolt(velocity);
        tuneMotors(record);
    }
}

void Joints::write(JPH::StreamOut& stream, const Joint::Motor& motor) {
    stream.Write(motor.state);
    stream.Write(motor.spring.mode);
    for (const float value : {motor.targetVelocity, motor.targetPosition, motor.maxForce, motor.maxTorque, motor.spring.frequency, motor.spring.stiffness, motor.spring.damping}) {
        stream.Write(value);
    }
}

void Joints::read(JPH::StreamIn& stream, Joint::Motor& motor) {
    stream.Read(motor.state);
    stream.Read(motor.spring.mode);
    for (float* value : {&motor.targetVelocity, &motor.targetPosition, &motor.maxForce, &motor.maxTorque, &motor.spring.frequency, &motor.spring.stiffness, &motor.spring.damping}) {
        stream.Read(*value);
    }
}

void Joints::tuneMotors(const Record& record) {
    JPH::TwoBodyConstraint& constraint = *record.constraint;
    switch (record.type) {
    case Joint::Type::Hinge:
        dynamic_cast<JPH::HingeConstraint&>(constraint).GetMotorSettings() = toJolt(record.main);
        return;
    case Joint::Type::Slider:
        dynamic_cast<JPH::SliderConstraint&>(constraint).GetMotorSettings() = toJolt(record.main);
        return;
    case Joint::Type::Path:
        dynamic_cast<JPH::PathConstraint&>(constraint).GetPositionMotorSettings() = toJolt(record.main);
        return;
    case Joint::Type::SwingTwist: {
        auto& swing = dynamic_cast<JPH::SwingTwistConstraint&>(constraint);
        swing.GetTwistMotorSettings() = toJolt(record.main);
        swing.GetSwingMotorSettings() = toJolt(record.swing);
        return;
    }
    case Joint::Type::SixDof: {
        auto& six = dynamic_cast<JPH::SixDOFConstraint&>(constraint);
        for (std::size_t index = 0; index < record.axes.size(); ++index) {
            six.GetMotorSettings(static_cast<JPH::SixDOFConstraintSettings::EAxis>(index)) = toJolt(record.axes[index].motor);
        }

        return;
    }
    default:
        return;
    }
}

bool Joints::isRigid(const Joint::Spring& spring) noexcept {
    return spring.mode == Joint::SpringMode::Frequency ? spring.frequency <= 0.0F : spring.stiffness <= 0.0F;
}

std::optional<Joint::Spring> Joints::softOf(const Joint::Spring& spring) noexcept {
    return isRigid(spring) ? std::nullopt : std::optional(spring);
}

void Joints::addRows(const Record& record, JointRows3D& reader) {
    switch (record.type) {
    case Joint::Type::Fixed:
        reader.lockPoint();
        reader.lockTurn();
        return;
    case Joint::Type::Point:
        reader.lockPoint();
        return;
    case Joint::Type::Cone: {
        const auto& cone = dynamic_cast<const JPH::ConeConstraint&>(*record.constraint);
        reader.lockPoint();
        reader.limitCone(math::Math::acos(std::clamp(cone.GetCosHalfConeAngle(), -1.0F, 1.0F)));
        return;
    }
    case Joint::Type::SwingTwist:
        addSwingTwistRows(record, reader);
        return;
    case Joint::Type::Distance: {
        const auto& distance = dynamic_cast<const JPH::DistanceConstraint&>(*record.constraint);
        reader.limitLength(distance.GetMinDistance(), distance.GetMaxDistance(), softOf(record.limitSpring));
        return;
    }
    case Joint::Type::Hinge:
        addHingeRows(record, reader);
        return;
    case Joint::Type::Slider:
        addSliderRows(record, reader);
        return;
    case Joint::Type::SixDof:
        addSixDofRows(record, reader);
        return;
    case Joint::Type::Path:
        addPathRows(record, reader);
        return;
    case Joint::Type::Gear:
        addGearRows(record, reader);
        return;
    case Joint::Type::RackAndPinion:
        addRackRows(record, reader);
        return;
    case Joint::Type::Pulley:
        addPulleyRows(record, reader);
        return;
    }
}

void Joints::addMotorRow(JointRows3D& reader, const JointRows3D::Part& first, const JointRows3D::Part& second, const Joint::Motor& motor, float velocity, float depth, float friction) {
    const float most = second.turn ? motor.maxTorque : motor.maxForce;
    switch (motor.state) {
    case Joint::MotorState::Velocity:
        reader.add(first, second, 0.0F, velocity, -most, most);
        return;
    case Joint::MotorState::Position:
        reader.add(first, second, depth, velocity, -most, most, motor.spring);
        return;
    case Joint::MotorState::Off:
        if (friction > 0.0F) {
            reader.add(first, second, 0.0F, 0.0F, -friction, friction);
        }

        return;
    }
}

// A free move and a fixed one are limits too, the widest ones and the ones of a single place.
MotorAim3D::Limits Joints::limitsOf(const Joint::AxisSettings& settings) noexcept {
    switch (settings.mode) {
    case Joint::AxisMode::Fixed:
        return {};
    case Joint::AxisMode::Limited:
        return {.lower = settings.lower, .upper = settings.upper, .soft = !isRigid(settings.limitSpring)};
    case Joint::AxisMode::Free:
        break;
    }

    return {.lower = -FLT_MAX, .upper = FLT_MAX};
}

MotorAim3D::Limits Joints::limitsOf(const Record& record) {
    return {.lower = getLimit(record, true), .upper = getLimit(record, false), .soft = !isRigid(record.limitSpring)};
}

// The solver works on a motor and on the limits of its joint one after the other and adds up what they push over the steps, so every motor aims within the limits before the step.
void Joints::aimMotors(const Record& record, float seconds) {
    switch (record.type) {
    case Joint::Type::Hinge:
        aimHinge(record, seconds);
        return;
    case Joint::Type::Slider:
        aimSlider(record, seconds);
        return;
    case Joint::Type::SwingTwist:
        aimSwingTwist(record, seconds);
        return;
    case Joint::Type::SixDof:
        aimSixDof(record, seconds);
        return;
    case Joint::Type::Path:
        aimPath(record);
        return;
    default:
        return;
    }
}

void Joints::aimHinge(const Record& record, float seconds) {
    auto& hinge = dynamic_cast<JPH::HingeConstraint&>(*record.constraint);
    if (!hinge.HasLimits() || record.main.state == Joint::MotorState::Off) {
        return;
    }

    const MotorAim3D::Limits limits = limitsOf(record);
    const float angle = hinge.GetCurrentAngle();
    const std::optional<float> speed = MotorAim3D::boundSpeed(record.main.targetVelocity, angle, limits, seconds);
    hinge.SetTargetAngularVelocity(speed.value_or(0.0F));
    hinge.SetTargetAngle(MotorAim3D::boundAngle(record.main.targetPosition, angle, limits));
    hinge.SetMotorState(aimedState(record.main, speed));
}

void Joints::aimSlider(const Record& record, float seconds) {
    auto& slider = dynamic_cast<JPH::SliderConstraint&>(*record.constraint);
    if (!slider.HasLimits() || record.main.state == Joint::MotorState::Off) {
        return;
    }

    const std::optional<float> speed = MotorAim3D::boundSpeed(record.main.targetVelocity, slider.GetCurrentPosition(), limitsOf(record), seconds);
    slider.SetTargetVelocity(speed.value_or(0.0F));
    slider.SetMotorState(aimedState(record.main, speed));
}

// The end of a path that does not loop stops its body as a limit does, and the path knows where the body stood as the last step began.
void Joints::aimPath(const Record& record) {
    auto& path = dynamic_cast<JPH::PathConstraint&>(*record.constraint);
    if (path.GetPath()->IsLooping() || record.main.state == Joint::MotorState::Off) {
        return;
    }

    const float speed = record.main.targetVelocity;
    const bool ended = speed < 0.0F ? path.GetPathFraction() <= 0.0F : path.GetPathFraction() >= path.GetPath()->GetPathMaxFraction();
    path.SetTargetVelocity(ended ? 0.0F : speed);
}

void Joints::aimSwingTwist(const Record& record, float seconds) {
    if (record.main.state == Joint::MotorState::Off && record.swing.state == Joint::MotorState::Off) {
        return;
    }

    auto& swing = dynamic_cast<JPH::SwingTwistConstraint&>(*record.constraint);
    const math::Quat relative = frameBetween(*record.constraint).rotation;
    const MotorAim3D::Limits twist = limitsOf(record);
    math::Vec3 spin = Converter::fromJolt(toSwingTwistSpace(record.targetAngularVelocity));
    spin.x = MotorAim3D::boundSpeed(spin.x, relative.getTwistAngle(math::Vec3::right()), twist, seconds).value_or(0.0F);
    spin = MotorAim3D::boundSwing(spin, relative, swing.GetPlaneHalfConeAngle(), swing.GetNormalHalfConeAngle(), seconds);
    swing.SetTargetAngularVelocityCS(Converter::toJolt(spin));
    swing.SetTargetOrientationCS(Converter::toJolt(MotorAim3D::boundTwist(Converter::fromJolt(toSwingTwistSpace(record.targetRotation)), relative, twist)));
}

void Joints::aimSixDof(const Record& record, float seconds) {
    const auto isOff = [](const Joint::AxisSettings& settings) { return settings.motor.state == Joint::MotorState::Off; };
    if (std::ranges::all_of(record.axes, isOff)) {
        return;
    }

    auto& six = dynamic_cast<JPH::SixDOFConstraint&>(*record.constraint);
    const Frame frame = frameBetween(*record.constraint);
    const std::array<float, 3> moves{frame.move.x, frame.move.y, frame.move.z};
    std::array<float, 3> speeds{};
    std::array<float, 3> targets{};
    for (std::size_t index = 0; index < moves.size(); ++index) {
        const Joint::AxisSettings& settings = record.axes[index];
        const MotorAim3D::Limits limits = limitsOf(settings);
        const std::optional<float> speed = MotorAim3D::boundSpeed(settings.motor.targetVelocity, moves[index], limits, seconds);
        speeds[index] = speed.value_or(0.0F);
        targets[index] = MotorAim3D::boundTarget(settings.motor.targetPosition, limits);
        six.SetMotorState(static_cast<JPH::SixDOFConstraintSettings::EAxis>(index), aimedState(settings.motor, speed));
    }

    const MotorAim3D::Limits twist = limitsOf(record.axes[3]);
    math::Vec3 spin = Converter::fromJolt(gatherTargets(record, 3, true));
    spin.x = twist.soft ? spin.x : MotorAim3D::boundSpeed(spin.x, frame.rotation.getTwistAngle(math::Vec3::right()), twist, seconds).value_or(0.0F);
    spin = MotorAim3D::boundSwing(spin, frame.rotation, swingOf(record.axes[4]), swingOf(record.axes[5]), seconds);
    six.SetTargetVelocityCS(JPH::Vec3(speeds[0], speeds[1], speeds[2]));
    six.SetTargetPositionCS(JPH::Vec3(targets[0], targets[1], targets[2]));
    six.SetTargetAngularVelocityCS(Converter::toJolt(spin));
    six.SetTargetOrientationCS(Converter::toJolt(MotorAim3D::boundTwist(record.targetRotation, frame.rotation, twist)));
}

JPH::EMotorState Joints::aimedState(const Joint::Motor& motor, const std::optional<float>& speed) noexcept {
    return motor.state == Joint::MotorState::Velocity && !speed ? JPH::EMotorState::Off : toJolt(motor.state);
}

Joints::Frame Joints::frameBetween(const JPH::TwoBodyConstraint& constraint) {
    const JPH::RMat44 first = constraint.GetBody1()->GetCenterOfMassTransform() * constraint.GetConstraintToBody1Matrix();
    const JPH::RMat44 second = constraint.GetBody2()->GetCenterOfMassTransform() * constraint.GetConstraintToBody2Matrix();
    const JPH::Quat turn = first.GetQuaternion();
    const JPH::Vec3 between(second.GetTranslation() - first.GetTranslation());
    return {.rotation = Converter::fromJolt((turn.Conjugated() * second.GetQuaternion()).Normalized()), .move = Converter::fromJolt(turn.Conjugated() * between)};
}

// The turn left to the target is twice the vector part of the rotation that takes the frame there, which keeps its sign however far the frame stands from the target.
std::array<float, 3> Joints::turnsTo(const math::Quat& relative, const math::Quat& target, unsigned axes) {
    const JPH::Quat current = Converter::toJolt(relative);
    const JPH::Quat toward = Converter::toJolt(target);
    const JPH::Quat closest = current.Dot(toward) > 0.0F ? toward : -toward;
    const JPH::Quat difference = current.Conjugated() * closest;
    JPH::Quat kept = difference;
    switch (axes) {
    case 0b001U:
        kept = difference.GetTwist(JPH::Vec3::sAxisX());
        break;
    case 0b010U:
        kept = difference.GetTwist(JPH::Vec3::sAxisY());
        break;
    case 0b100U:
        kept = difference.GetTwist(JPH::Vec3::sAxisZ());
        break;
    case 0b011U:
        kept = difference * difference.GetTwist(JPH::Vec3::sAxisZ()).Conjugated();
        break;
    case 0b101U:
        kept = difference * difference.GetTwist(JPH::Vec3::sAxisY()).Conjugated();
        break;
    case 0b110U:
        kept = difference * difference.GetTwist(JPH::Vec3::sAxisX()).Conjugated();
        break;
    default:
        break;
    }

    const JPH::Vec3 turns = kept.GetXYZ() * 2.0F;
    return {turns.GetX(), turns.GetY(), turns.GetZ()};
}

void Joints::addHingeRows(const Record& record, JointRows3D& reader) {
    const auto& hinge = dynamic_cast<const JPH::HingeConstraint&>(*record.constraint);
    const math::Vec3 axis = reader.getAxis(0);
    const float angle = hinge.GetCurrentAngle();
    const float target = hinge.HasLimits() ? MotorAim3D::boundAngle(record.main.targetPosition, angle, limitsOf(record)) : angle + std::remainder(record.main.targetPosition - angle, 2.0F * JPH::JPH_PI);
    addMotorRow(reader, reader.getFirstPart(true, axis), reader.getSecondPart(true, axis), record.main, record.main.targetVelocity, target - angle, hinge.GetMaxFrictionTorque());
    reader.lockPoint();
    reader.lockHinge();
    if (hinge.HasLimits()) {
        reader.limitTurn(axis, angle, hinge.GetLimitsMin(), hinge.GetLimitsMax(), softOf(record.limitSpring));
    }
}

void Joints::addSliderRows(const Record& record, JointRows3D& reader) {
    const auto& slider = dynamic_cast<const JPH::SliderConstraint&>(*record.constraint);
    const math::Vec3 axis = reader.getAxis(0);
    const float position = reader.getMove(axis);
    const float target = MotorAim3D::boundTarget(record.main.targetPosition, limitsOf(record));
    addMotorRow(reader, reader.getFirstPart(false, axis), reader.getSecondPart(false, axis), record.main, record.main.targetVelocity, target - position, slider.GetMaxFrictionForce());
    reader.lockMove(reader.getAxis(1));
    reader.lockMove(reader.getAxis(2));
    reader.lockTurn();
    if (slider.HasLimits()) {
        reader.limitMove(axis, position, slider.GetLimitsMin(), slider.GetLimitsMax(), softOf(record.limitSpring));
    }
}

// A twist that may turn all the way around has no limit. The motors drive the turns around the axes of the frame of the second body, the twist around its `x` and the swing around its `y` and `z`, toward the target rotation and at the target angular velocity in the frame of the joint.
void Joints::addSwingTwistRows(const Record& record, JointRows3D& reader) {
    const auto& swing = dynamic_cast<const JPH::SwingTwistConstraint&>(*record.constraint);
    const math::Quat target = MotorAim3D::boundTwist(Converter::fromJolt(swing.GetTargetOrientationCS()), reader.getRelative(), limitsOf(record));
    const std::array<float, 3> turns = turnsTo(reader.getRelative(), target, 0b111U);
    const math::Vec3 velocity = Converter::fromJolt(swing.GetTargetAngularVelocityCS());
    const std::array<float, 3> velocities{velocity.x, velocity.y, velocity.z};
    const float friction = swing.GetMaxFrictionTorque();
    for (int index = 0; index < 3; ++index) {
        const Joint::Motor& motor = index == 0 ? record.main : record.swing;
        const auto each = static_cast<std::size_t>(index);
        const math::Vec3 axis = reader.getSecondAxis(index);
        addMotorRow(reader, reader.getFirstPart(true, axis), reader.getSecondPart(true, axis), motor, velocities[each], turns[each], friction);
    }

    reader.lockPoint();
    if (swing.GetTwistMinAngle() > -JPH::JPH_PI || swing.GetTwistMaxAngle() < JPH::JPH_PI) {
        reader.limitTurn(reader.getAxis(0), reader.getTwist(), swing.GetTwistMinAngle(), swing.GetTwistMaxAngle());
    }

    reader.limitSwing(swing.GetPlaneHalfConeAngle(), swing.GetNormalHalfConeAngle());
}

// The half angle that a turn of a six degrees of freedom joint swings within: none for a fixed turn, its upper limit for a rigid limit, which the world keeps even on both sides, and half a turn otherwise, which bounds nothing.
float Joints::swingOf(const Joint::AxisSettings& settings) noexcept {
    if (settings.mode == Joint::AxisMode::Fixed) {
        return 0.0F;
    }

    if (settings.mode == Joint::AxisMode::Limited && isRigid(settings.limitSpring)) {
        return std::clamp(settings.upper, 0.0F, JPH::JPH_PI);
    }

    return JPH::JPH_PI;
}

// The moves of a six degrees of freedom joint lock or stay within their limits along the axes of its frame, and its turns lock together, or twist around its axis and swing within the ellipse of their limits as a swing twist joint does.
void Joints::addSixDofRows(const Record& record, JointRows3D& reader) {
    addSixDofMotorRows(record, dynamic_cast<const JPH::SixDOFConstraint&>(*record.constraint), reader);
    for (int index = 0; index < 3; ++index) {
        const Joint::AxisSettings& settings = record.axes[static_cast<std::size_t>(index)];
        const math::Vec3 axis = reader.getAxis(index);
        if (settings.mode == Joint::AxisMode::Fixed) {
            reader.lockMove(axis);
        } else if (settings.mode == Joint::AxisMode::Limited) {
            reader.limitMove(axis, reader.getMove(axis), settings.lower, settings.upper, softOf(settings.limitSpring));
        }
    }

    const bool fixedTurns = std::ranges::all_of(record.axes.begin() + 3, record.axes.end(), [](const Joint::AxisSettings& settings) { return settings.mode == Joint::AxisMode::Fixed; });
    if (fixedTurns) {
        reader.lockTurn();
    } else {
        const Joint::AxisSettings& twist = record.axes[3];
        if (twist.mode == Joint::AxisMode::Fixed) {
            reader.limitTurn(reader.getAxis(0), reader.getTwist(), 0.0F, 0.0F);
        } else if (twist.mode == Joint::AxisMode::Limited && isRigid(twist.limitSpring)) {
            reader.limitTurn(reader.getAxis(0), reader.getTwist(), twist.lower, twist.upper);
        }

        reader.limitSwing(swingOf(record.axes[4]), swingOf(record.axes[5]));
    }
}

// The motors of the moves drive along the axes of the frame of the first body, those of the turns around the axes of the frame of the second, and a fixed axis takes no motor and no friction. The turns that a motor of position drives close only their own part of the turn to the target rotation.
void Joints::addSixDofMotorRows(const Record& record, const JPH::SixDOFConstraint& six, JointRows3D& reader) {
    for (std::size_t index = 0; index < 3; ++index) {
        const Joint::AxisSettings& settings = record.axes[index];
        const math::Vec3 axis = reader.getAxis(static_cast<int>(index));
        if (settings.mode != Joint::AxisMode::Fixed) {
            const float target = MotorAim3D::boundTarget(settings.motor.targetPosition, limitsOf(settings));
            addMotorRow(reader, reader.getFirstPart(false, axis), reader.getSecondPart(false, axis), settings.motor, settings.motor.targetVelocity, target - reader.getMove(axis), settings.friction);
        }
    }

    unsigned driven = 0U;
    for (std::size_t index = 0; index < 3; ++index) {
        if (record.axes[index + 3].motor.state == Joint::MotorState::Position) {
            driven |= 1U << index;
        }
    }

    const math::Quat target = MotorAim3D::boundTwist(Converter::fromJolt(six.GetTargetOrientationCS()), reader.getRelative(), limitsOf(record.axes[3]));
    const std::array<float, 3> turns = turnsTo(reader.getRelative(), target, driven);
    for (std::size_t index = 0; index < 3; ++index) {
        const Joint::AxisSettings& settings = record.axes[index + 3];
        if (settings.mode != Joint::AxisMode::Fixed) {
            const math::Vec3 axis = reader.getSecondAxis(static_cast<int>(index));
            addMotorRow(reader, reader.getFirstPart(true, axis), reader.getSecondPart(true, axis), settings.motor, settings.motor.targetVelocity, turns[index], settings.friction);
        }
    }
}

// The motor drives the second body along the tangent toward its share of the path, whose distance the world measures in that share. The point of the body stays on the path where the path comes closest to it, as the world finds it: two rows across the path hold it there, with the point of the first body under it, the ends of a path that does not loop stop it, and its turn follows the rotation of the joint.
void Joints::addPathRows(const Record& record, JointRows3D& reader) {
    const auto& constraint = dynamic_cast<const JPH::PathConstraint&>(*record.constraint);
    const JPH::PathConstraintPath& path = *constraint.GetPath();
    const math::Quat& rotation = reader.getFirstRotation();
    const math::Vec3 point = reader.getSecondPoint();
    const JPH::Vec3 local = Converter::toJolt(rotation.getInverse().rotate(point - reader.getFirstPoint()));
    const float fraction = path.GetClosestPoint(local, constraint.GetPathFraction());
    JPH::Vec3 onPath;
    JPH::Vec3 tangent;
    JPH::Vec3 normal;
    JPH::Vec3 binormal;
    path.GetPointOnPath(fraction, onPath, tangent, normal, binormal);

    const math::Vec3 along = rotation.rotate(Converter::fromJolt(tangent));
    const math::Vec3 up = rotation.rotate(Converter::fromJolt(normal));
    const math::Vec3 side = rotation.rotate(Converter::fromJolt(binormal));
    const math::Vec3 away = point - (reader.getFirstPoint() + rotation.rotate(Converter::fromJolt(onPath)));
    const float last = path.GetPathMaxFraction();
    const JointRows3D::Part forward{.direction = along, .point = point};
    float error = fraction - constraint.GetTargetPathFraction();
    if (path.IsLooping()) {
        const float half = 0.5F * last;
        error = std::fmod(error, last);
        if (error > half) {
            error -= last;
        } else if (error < -half) {
            error += last;
        }
    }

    addMotorRow(reader, forward, forward, record.main, record.main.targetVelocity, -error, constraint.GetMaxFrictionForce());
    const float infinite = std::numeric_limits<float>::infinity();
    for (const math::Vec3 across : {up, side}) {
        const JointRows3D::Part part{.direction = across, .point = point};
        reader.add(part, part, -math::Vec3::dot(away, across), 0.0F, -infinite, infinite);
    }

    const JointRows3D::Part backward{.direction = -along, .point = point};
    if (!path.IsLooping() && fraction <= 0.0F) {
        reader.add(forward, forward, -math::Vec3::dot(away, along), 0.0F, 0.0F, infinite);
    } else if (!path.IsLooping() && fraction >= last) {
        reader.add(backward, backward, math::Vec3::dot(away, along), 0.0F, 0.0F, infinite);
    }

    switch (record.pathRotation) {
    case Joint::PathRotation::Free:
        break;
    case Joint::PathRotation::AroundTangent:
        reader.lockAxes(along, reader.getSecondAxis(0), up, side);
        break;
    case Joint::PathRotation::AroundNormal:
        reader.lockAxes(up, reader.getSecondAxis(2), along, side);
        break;
    case Joint::PathRotation::AroundBinormal:
        reader.lockAxes(side, reader.getSecondAxis(1), along, up);
        break;
    case Joint::PathRotation::WithPath:
        reader.lockTurnAt(frameOf(tangent, normal, binormal));
        break;
    case Joint::PathRotation::Fixed: {
        JPH::Vec3 start;
        JPH::Vec3 startTangent;
        JPH::Vec3 startNormal;
        JPH::Vec3 startBinormal;
        path.GetPointOnPath(record.pathStart, start, startTangent, startNormal, startBinormal);
        reader.lockTurnAt(frameOf(startTangent, startNormal, startBinormal));
        break;
    }
    }
}

// The frame of a path at a point has its `x` along the tangent, its `y` along the binormal and its `z` along the normal, as the world lays it.
math::Quat Joints::frameOf(JPH::Vec3 tangent, JPH::Vec3 normal, JPH::Vec3 binormal) {
    const JPH::Mat44 frame(JPH::Vec4(tangent, 0.0F), JPH::Vec4(binormal, 0.0F), JPH::Vec4(normal, 0.0F), JPH::Vec4(0.0F, 0.0F, 0.0F, 1.0F));
    return Converter::fromJolt(frame.GetQuaternion());
}

// A gear turns its first body `ratio` times for each turn of its second, so the turn of the first around its axis and `ratio` times the turn of the second around its own add up to nothing, and the angles of the hinges that the gear follows tell how far the two drifted, as the world measures them.
void Joints::addGearRows(const Record& record, JointRows3D& reader) {
    const float ratio = record.ratio;
    const float first = dynamic_cast<const JPH::HingeConstraint&>(*record.parts[0]).GetCurrentAngle();
    const float second = dynamic_cast<const JPH::HingeConstraint&>(*record.parts[1]).GetCurrentAngle();
    const float drift = JPH::CenterAngleAroundZero(std::fmod(first + ratio * second, 2.0F * JPH::JPH_PI));
    const float infinite = std::numeric_limits<float>::infinity();
    reader.add(reader.getFirstPart(true, -reader.getAxis(0)), reader.getSecondPart(true, reader.getSecondAxis(0) * ratio), -drift, 0.0F, -infinite, infinite);
}

// A rack and pinion turns its pinion, the first body, around its axis by `ratio` radians for each meter that its rack, the second body, moves along its own axis, which moves the center of mass of the rack, and the angle of the hinge and the position of the slider that it follows tell how far the two drifted, as the world measures them.
void Joints::addRackRows(const Record& record, JointRows3D& reader) {
    const float ratio = record.ratio;
    const float angle = dynamic_cast<const JPH::HingeConstraint&>(*record.parts[0]).GetCurrentAngle();
    const float position = dynamic_cast<const JPH::SliderConstraint&>(*record.parts[1]).GetCurrentPosition();
    const float drift = JPH::CenterAngleAroundZero(std::fmod(angle - ratio * position, 2.0F * JPH::JPH_PI));
    const JointRows3D::Part rack{.direction = reader.getSecondAxis(0) * -ratio, .point = reader.getSecondCenter()};
    const float infinite = std::numeric_limits<float>::infinity();
    reader.add(reader.getFirstPart(true, -reader.getAxis(0)), rack, -drift, 0.0F, -infinite, infinite);
}

// A pulley keeps the length of its first rope and `ratio` times the length of its second between its limits, where each rope runs from its fixed point to the point of its body, or hangs straight down while the two meet, as the world measures them.
void Joints::addPulleyRows(const Record& record, JointRows3D& reader) {
    const auto& pulley = dynamic_cast<const JPH::PulleyConstraint&>(*record.constraint);
    const float ratio = record.ratio;
    const math::Vec3 firstRope = reader.getFirstPoint() - Converter::fromJolt(pulley.GetFixedPosition1());
    const math::Vec3 secondRope = reader.getSecondPoint() - Converter::fromJolt(pulley.GetFixedPosition2());
    const float firstLength = firstRope.getLength();
    const float secondLength = secondRope.getLength();
    const math::Vec3 down{0.0F, -1.0F, 0.0F};
    const math::Vec3 firstDirection = firstLength > 0.0F ? firstRope / firstLength : down;
    const math::Vec3 secondDirection = secondLength > 0.0F ? secondRope / secondLength : down;
    const float length = firstLength + ratio * secondLength;
    const float infinite = std::numeric_limits<float>::infinity();
    const JointRows3D::Part firstLonger{.direction = -firstDirection, .point = reader.getFirstPoint()};
    const JointRows3D::Part secondLonger{.direction = secondDirection * ratio, .point = reader.getSecondPoint()};
    const JointRows3D::Part firstShorter{.direction = firstDirection, .point = reader.getFirstPoint()};
    const JointRows3D::Part secondShorter{.direction = secondDirection * -ratio, .point = reader.getSecondPoint()};
    reader.add(firstLonger, secondLonger, pulley.GetMinLength() - length, 0.0F, 0.0F, infinite);
    reader.add(firstShorter, secondShorter, length - pulley.GetMaxLength(), 0.0F, 0.0F, infinite);
}

Joint::Spring Joints::getLimitSpring(JointId id) const {
    return getRecord(id).limitSpring;
}

void Joints::setLimitSpring(JointId id, const Joint::Spring& value) {
    Record& record = getRecord(id);
    JPH::TwoBodyConstraint& constraint = *record.constraint;
    record.limitSpring = value;
    if (record.type == Joint::Type::Hinge) {
        dynamic_cast<JPH::HingeConstraint&>(constraint).SetLimitsSpringSettings(toJolt(value));
    } else if (record.type == Joint::Type::Slider) {
        dynamic_cast<JPH::SliderConstraint&>(constraint).SetLimitsSpringSettings(toJolt(value));
    } else {
        dynamic_cast<JPH::DistanceConstraint&>(constraint).SetLimitsSpringSettings(toJolt(value));
    }

    wake(record);
}

Joint::Motor Joints::getMotor(JointId id, Joint::MotorSlot slot) const {
    const Record& record = getRecord(id);
    switch (slot) {
    case Joint::MotorSlot::Main:
        return record.main;
    case Joint::MotorSlot::Swing:
        return record.swing;
    default:
        return record.axes[static_cast<std::size_t>(slot) - static_cast<std::size_t>(Joint::MotorSlot::X)].motor;
    }
}

void Joints::setMotor(JointId id, Joint::MotorSlot slot, const Joint::Motor& value) {
    Record& record = getRecord(id);
    switch (slot) {
    case Joint::MotorSlot::Main:
        record.main = value;
        break;
    case Joint::MotorSlot::Swing:
        record.swing = value;
        break;
    default:
        record.axes[static_cast<std::size_t>(slot) - static_cast<std::size_t>(Joint::MotorSlot::X)].motor = value;
        break;
    }

    applyMotor(record, slot);
    wake(record);
}

// A motor of position on a path drives toward its share of the path, and the targets of six degrees of freedom gather the targets of the motors of its axes.
void Joints::applyMotor(Record& record, Joint::MotorSlot slot) {
    tuneMotors(record);
    JPH::TwoBodyConstraint& constraint = *record.constraint;
    switch (record.type) {
    case Joint::Type::Hinge: {
        if (slot != Joint::MotorSlot::Main) {
            return;
        }

        auto& hinge = dynamic_cast<JPH::HingeConstraint&>(constraint);
        hinge.SetTargetAngularVelocity(record.main.targetVelocity);
        hinge.SetTargetAngle(hinge.HasLimits() ? record.main.targetPosition : std::remainder(record.main.targetPosition, 2.0F * JPH::JPH_PI));
        hinge.SetMotorState(toJolt(record.main.state));
        return;
    }
    case Joint::Type::Slider: {
        if (slot != Joint::MotorSlot::Main) {
            return;
        }

        auto& slider = dynamic_cast<JPH::SliderConstraint&>(constraint);
        slider.SetTargetVelocity(record.main.targetVelocity);
        slider.SetTargetPosition(record.main.targetPosition);
        slider.SetMotorState(toJolt(record.main.state));
        return;
    }
    case Joint::Type::Path: {
        if (slot != Joint::MotorSlot::Main) {
            return;
        }

        auto& path = dynamic_cast<JPH::PathConstraint&>(constraint);
        path.SetTargetVelocity(record.main.targetVelocity);
        path.SetTargetPathFraction(record.main.targetPosition * path.GetPath()->GetPathMaxFraction());
        path.SetPositionMotorState(toJolt(record.main.state));
        return;
    }
    case Joint::Type::SwingTwist: {
        auto& swing = dynamic_cast<JPH::SwingTwistConstraint&>(constraint);
        swing.SetTargetOrientationCS(toSwingTwistSpace(record.targetRotation));
        swing.SetTargetAngularVelocityCS(toSwingTwistSpace(record.targetAngularVelocity));
        swing.SetTwistMotorState(toJolt(record.main.state));
        swing.SetSwingMotorState(toJolt(record.swing.state));
        return;
    }
    case Joint::Type::SixDof: {
        if (slot == Joint::MotorSlot::Main || slot == Joint::MotorSlot::Swing) {
            return;
        }

        auto& six = dynamic_cast<JPH::SixDOFConstraint&>(constraint);
        const std::size_t index = static_cast<std::size_t>(slot) - static_cast<std::size_t>(Joint::MotorSlot::X);
        const auto axis = static_cast<JPH::SixDOFConstraintSettings::EAxis>(index);
        six.SetTargetVelocityCS(gatherTargets(record, 0, true));
        six.SetTargetPositionCS(gatherTargets(record, 0, false));
        six.SetTargetAngularVelocityCS(gatherTargets(record, 3, true));
        six.SetTargetOrientationCS(Converter::toJolt(record.targetRotation));
        six.SetMotorState(axis, toJolt(record.axes[index].motor.state));
        return;
    }
    default:
        return;
    }
}

// The space of Jolt turns a quarter turn back around `x` from the space of the joint, which takes the normal from its `y` to its `z`.
JPH::Quat Joints::toSwingTwistSpace(const math::Quat& value) noexcept {
    const JPH::Quat turn = JPH::Quat::sRotation(JPH::Vec3::sAxisX(), -0.5F * JPH::JPH_PI);
    return (turn.Conjugated() * Converter::toJolt(value) * turn).Normalized();
}

JPH::Vec3 Joints::toSwingTwistSpace(math::Vec3 value) noexcept {
    return JPH::Quat::sRotation(JPH::Vec3::sAxisX(), 0.5F * JPH::JPH_PI) * Converter::toJolt(value);
}

JPH::Vec3 Joints::gatherTargets(const Record& record, std::size_t first, bool velocity) noexcept {
    std::array<float, 3> targets{};
    for (std::size_t each = 0; each < targets.size(); ++each) {
        const Joint::Motor& motor = record.axes[first + each].motor;
        targets[each] = velocity ? motor.targetVelocity : motor.targetPosition;
    }

    return {targets[0], targets[1], targets[2]};
}

// A fixed axis has a lower limit above its upper one, as Jolt reads it, and a free axis the widest limits.
float Joints::limitOf(const Joint::AxisSettings& settings, bool lower) noexcept {
    switch (settings.mode) {
    case Joint::AxisMode::Fixed:
        return lower ? FLT_MAX : -FLT_MAX;
    case Joint::AxisMode::Limited:
        return lower ? settings.lower : settings.upper;
    case Joint::AxisMode::Free:
        break;
    }

    return lower ? -FLT_MAX : FLT_MAX;
}

JPH::Vec3 Joints::gatherLimits(const Record& record, std::size_t first, bool lower) noexcept {
    return {limitOf(record.axes[first], lower), limitOf(record.axes[first + 1], lower), limitOf(record.axes[first + 2], lower)};
}

math::Quat Joints::getTargetRotation(JointId id) const {
    return getRecord(id).targetRotation;
}

void Joints::setTargetRotation(JointId id, const math::Quat& value) {
    Record& record = getRecord(id);
    record.targetRotation = value;
    if (record.type == Joint::Type::SwingTwist) {
        dynamic_cast<JPH::SwingTwistConstraint&>(*record.constraint).SetTargetOrientationCS(toSwingTwistSpace(value));
    } else {
        dynamic_cast<JPH::SixDOFConstraint&>(*record.constraint).SetTargetOrientationCS(Converter::toJolt(value));
    }

    wake(record);
}

math::Vec3 Joints::getTargetAngularVelocity(JointId id) const {
    return getRecord(id).targetAngularVelocity;
}

void Joints::setTargetAngularVelocity(JointId id, math::Vec3 value) {
    Record& record = getRecord(id);
    record.targetAngularVelocity = value;
    dynamic_cast<JPH::SwingTwistConstraint&>(*record.constraint).SetTargetAngularVelocityCS(toSwingTwistSpace(value));
    wake(record);
}

Joint::AxisSettings Joints::getAxis(JointId id, Joint::Axis axis) const {
    return getRecord(id).axes[static_cast<std::size_t>(axis)];
}

// Jolt holds the limits of the axes that move along and of the axes that turn as three of each, so a change of one axis sets the three of its kind again.
void Joints::setAxis(JointId id, Joint::Axis axis, const Joint::AxisSettings& value) {
    Record& record = getRecord(id);
    const auto index = static_cast<std::size_t>(axis);
    record.axes[index] = value;
    auto& six = dynamic_cast<JPH::SixDOFConstraint&>(*record.constraint);
    six.SetTranslationLimits(gatherLimits(record, 0, true), gatherLimits(record, 0, false));
    six.SetRotationLimits(gatherLimits(record, 3, true), gatherLimits(record, 3, false));
    const auto joltAxis = static_cast<JPH::SixDOFConstraintSettings::EAxis>(index);
    if (index < static_cast<std::size_t>(JPH::SixDOFConstraintSettings::EAxis::NumTranslation)) {
        six.SetLimitsSpringSettings(joltAxis, toJolt(value.limitSpring));
    }

    six.SetMaxFriction(joltAxis, value.friction);
    applyMotor(record, static_cast<Joint::MotorSlot>(static_cast<std::size_t>(Joint::MotorSlot::X) + index));
    wake(record);
}

} // namespace haylen::physics3d::jolt
