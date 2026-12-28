#include "3d/physics/jolt/Joints3D.hpp"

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

#include "3d/physics/jolt/Converter3D.hpp"
#include "3d/physics/jolt/MotorAim3D.hpp"
#include "haylen/math/Math.hpp"

namespace haylen::physics3d::jolt {

JPH::SpringSettings Joints3D::toJolt(const Joint3D::Spring& value) noexcept {
    switch (value.mode) {
    case Joint3D::SpringMode::Stiffness:
        return {JPH::ESpringMode::StiffnessAndDamping, value.stiffness, value.damping};
    case Joint3D::SpringMode::Acceleration:
        return {JPH::ESpringMode::MassNormalizedStiffnessAndDamping, value.stiffness, value.damping};
    case Joint3D::SpringMode::Frequency:
        break;
    }

    return {JPH::ESpringMode::FrequencyAndDamping, value.frequency, value.damping};
}

JPH::MotorSettings Joints3D::toJolt(const Joint3D::Motor& value) noexcept {
    JPH::MotorSettings settings;
    settings.mSpringSettings = toJolt(value.spring);
    settings.SetForceLimit(value.maxForce);
    settings.SetTorqueLimit(value.maxTorque);
    return settings;
}

JPH::EMotorState Joints3D::toJolt(Joint3D::MotorState value) noexcept {
    switch (value) {
    case Joint3D::MotorState::Velocity:
        return JPH::EMotorState::Velocity;
    case Joint3D::MotorState::Position:
        return JPH::EMotorState::PositionAndVelocity;
    case Joint3D::MotorState::Off:
        break;
    }

    return JPH::EMotorState::Off;
}

JPH::EPathRotationConstraintType Joints3D::toJolt(Joint3D::PathRotation value) noexcept {
    switch (value) {
    case Joint3D::PathRotation::AroundTangent:
        return JPH::EPathRotationConstraintType::ConstrainAroundTangent;
    case Joint3D::PathRotation::AroundNormal:
        return JPH::EPathRotationConstraintType::ConstrainAroundNormal;
    case Joint3D::PathRotation::AroundBinormal:
        return JPH::EPathRotationConstraintType::ConstrainAroundBinormal;
    case Joint3D::PathRotation::WithPath:
        return JPH::EPathRotationConstraintType::ConstrainToPath;
    case Joint3D::PathRotation::Fixed:
        return JPH::EPathRotationConstraintType::FullyConstrained;
    case Joint3D::PathRotation::Free:
        break;
    }

    return JPH::EPathRotationConstraintType::Free;
}

const Joints3D::Record& Joints3D::getRecord(JointId id) const {
    return records[indexOf(id)];
}

Joints3D::Record& Joints3D::getRecord(JointId id) {
    return records[indexOf(id)];
}

JPH::Body& Joints3D::getBody(std::optional<BodyId> id) const {
    if (!id) {
        return JPH::Body::sFixedToWorld;
    }

    return *system.GetBodyLockInterfaceNoLock().TryGetBody(Converter3D::toJoltBody(*id));
}

bool Joints3D::isValid(JointId id) const noexcept {
    const JointId place = id & kIndexMask;
    if (place == 0 || place > records.size()) {
        return false;
    }

    const Record& record = records[indexOf(id)];
    return record.constraint != nullptr && record.generation == static_cast<std::uint32_t>(id >> kIndexBits);
}

void Joints3D::collect(std::vector<JointId>& ids) const {
    ids.clear();
    for (std::size_t index = 0; index < records.size(); ++index) {
        if (records[index].constraint != nullptr) {
            ids.push_back(idOf(index));
        }
    }
}

// The spline is sampled into a path of Hermite curves in the space of the first body, with tangents from the samples around each one and normals that turn as little as the path does from one sample to the next.
JPH::Ref<JPH::PathConstraintPath> Joints3D::makePath(const math::Spline3D& spline, const JPH::Body& first) {
    const std::size_t count = std::clamp<std::size_t>(spline.getSegmentCount() * kSamplesPerSegment, kMinPathSamples, kMaxPathSamples);
    const bool closed = spline.isClosed();
    std::vector<JPH::Vec3> points;
    points.reserve(count);
    const JPH::RMat44 toBody = first.GetWorldTransform().InversedRotationTranslation();
    for (std::size_t index = 0; index < count; ++index) {
        const float t = static_cast<float>(index) / static_cast<float>(closed ? count : count - 1);
        points.push_back(toBody * Converter3D::toJolt(spline.getPoint(t)));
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

Joints3D::JointId Joints3D::create(Joint3D::Type type, BodyId firstId, std::optional<BodyId> secondId, const Joint3D::Options& options) {
    // Jolt measures the second body against the first, so a joint to the world takes the world as its first body and moves the body of the app against it, and each point goes with its body: the point of the body of the app to the second body of Jolt and the point in the world to the first.
    JPH::Body& first = secondId ? getBody(firstId) : JPH::Body::sFixedToWorld;
    JPH::Body& second = secondId ? getBody(secondId) : getBody(firstId);
    const JPH::RVec3 bodyPoint = Converter3D::toJolt(options.point);
    const JPH::RVec3 otherPoint = Converter3D::toJolt(options.secondPoint.value_or(options.point));
    const JPH::RVec3 point = secondId ? bodyPoint : otherPoint;
    const JPH::RVec3 secondPoint = secondId ? otherPoint : bodyPoint;
    const JPH::Vec3 axis = Converter3D::toJolt(options.axis).Normalized();
    const JPH::Vec3 normal = Converter3D::toJolt(options.normal).Normalized();
    JPH::Ref<JPH::TwoBodyConstraint> constraint;
    std::array<JPH::Ref<JPH::TwoBodyConstraint>, 2> parts{};
    float pathStart = 0.0F;

    // clang-format off
    switch (type) {
    case Joint3D::Type::Fixed: {
        JPH::FixedConstraintSettings settings;
        settings.mPoint1 = point;
        settings.mPoint2 = point;
        constraint = settings.Create(first, second);
        break;
    }
    case Joint3D::Type::Point: {
        JPH::PointConstraintSettings settings;
        settings.mPoint1 = point;
        settings.mPoint2 = secondPoint;
        constraint = settings.Create(first, second);
        break;
    }
    case Joint3D::Type::Distance: {
        JPH::DistanceConstraintSettings settings;
        settings.mPoint1 = point;
        settings.mPoint2 = secondPoint;
        settings.mMinDistance = options.lower.value_or(-1.0F);
        settings.mMaxDistance = options.upper.value_or(-1.0F);
        settings.mLimitsSpringSettings = toJolt(options.limitSpring);
        constraint = settings.Create(first, second);
        break;
    }
    case Joint3D::Type::Hinge: {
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
    case Joint3D::Type::Slider: {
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
    case Joint3D::Type::Cone: {
        JPH::ConeConstraintSettings settings;
        settings.mPoint1 = point;
        settings.mPoint2 = secondPoint;
        settings.mTwistAxis1 = settings.mTwistAxis2 = axis;
        settings.mHalfConeAngle = options.halfConeAngle;
        constraint = settings.Create(first, second);
        break;
    }
    case Joint3D::Type::SwingTwist: {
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
    case Joint3D::Type::SixDof: {
        JPH::SixDOFConstraintSettings settings;
        settings.mPosition1 = point;
        settings.mPosition2 = secondPoint;
        settings.mAxisX1 = settings.mAxisX2 = axis;
        settings.mAxisY1 = settings.mAxisY2 = normal;
        for (std::size_t index = 0; index < options.axes.size(); ++index) {
            const auto joltAxis = static_cast<JPH::SixDOFConstraintSettings::EAxis>(index);
            const Joint3D::AxisSettings& each = options.axes[index];
            if (each.mode == Joint3D::AxisMode::Fixed) {
                settings.MakeFixedAxis(joltAxis);
            } else if (each.mode == Joint3D::AxisMode::Limited) {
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
    case Joint3D::Type::Path: {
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
    case Joint3D::Type::Gear: {
        JPH::GearConstraintSettings settings;
        settings.mHingeAxis1 = axis;
        settings.mHingeAxis2 = Converter3D::toJolt(options.secondAxis).Normalized();
        settings.mRatio = options.ratio;
        JPH::Ref<JPH::GearConstraint> gear = dynamic_cast<JPH::GearConstraint*>(settings.Create(first, second));
        parts = {getRecord(options.joints[0].getId()).constraint, getRecord(options.joints[1].getId()).constraint};
        gear->SetConstraints(parts[0], parts[1]);
        constraint = gear.GetPtr();
        break;
    }
    case Joint3D::Type::RackAndPinion: {
        JPH::RackAndPinionConstraintSettings settings;
        settings.mHingeAxis = axis;
        settings.mSliderAxis = Converter3D::toJolt(options.secondAxis).Normalized();
        settings.mRatio = options.ratio;
        JPH::Ref<JPH::RackAndPinionConstraint> rack = dynamic_cast<JPH::RackAndPinionConstraint*>(settings.Create(first, second));
        parts = {getRecord(options.joints[0].getId()).constraint, getRecord(options.joints[1].getId()).constraint};
        rack->SetConstraints(parts[0], parts[1]);
        constraint = rack.GetPtr();
        break;
    }
    case Joint3D::Type::Pulley: {
        JPH::PulleyConstraintSettings settings;
        settings.mBodyPoint1 = point;
        settings.mBodyPoint2 = secondPoint;
        settings.mFixedPoint1 = Converter3D::toJolt(options.fixedPoint);
        settings.mFixedPoint2 = Converter3D::toJolt(options.secondFixedPoint);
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
    record.halfConeAngle = options.halfConeAngle;
    const JointId id = idOf(index);
    for (const Joint3D::MotorSlot slot : {Joint3D::MotorSlot::Main, Joint3D::MotorSlot::Swing, Joint3D::MotorSlot::X, Joint3D::MotorSlot::Y, Joint3D::MotorSlot::Z, Joint3D::MotorSlot::RotationX, Joint3D::MotorSlot::RotationY, Joint3D::MotorSlot::RotationZ}) {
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
void Joints3D::wake(const Record& record) const {
    for (const std::optional<BodyId> id : {std::optional(record.first), record.second}) {
        if (id && getBody(id).IsInBroadPhase()) {
            system.GetBodyInterfaceNoLock().ActivateBody(Converter3D::toJoltBody(*id));
        }
    }
}

void Joints3D::wakeBodiesOf(BodyId body) const {
    for (const Record& record : records) {
        if (record.constraint != nullptr && (record.first == body || record.second == body)) {
            wake(record);
        }
    }
}

// The bodies of a joint wake as it goes, so a body that a joint held up while it slept falls instead of hanging where the joint left it. A gear or a rack and pinion reads the bodies of the joints it follows in every step, so it goes with the first of them.
void Joints3D::destroy(JointId id) {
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

void Joints3D::destroyJointsOf(BodyId body) {
    for (std::size_t index = 0; index < records.size(); ++index) {
        const Record& record = records[index];
        if (record.constraint != nullptr && (record.first == body || record.second == body)) {
            destroy(idOf(index));
        }
    }
}

Joint3D::Type Joints3D::getType(JointId id) const {
    return getRecord(id).type;
}

std::pair<Joints3D::BodyId, std::optional<Joints3D::BodyId>> Joints3D::getBodies(JointId id) const {
    const Record& record = getRecord(id);
    return {record.first, record.second};
}

bool Joints3D::isEnabled(JointId id) const {
    return getRecord(id).constraint->GetEnabled();
}

void Joints3D::setEnabled(JointId id, bool value) {
    const Record& record = getRecord(id);
    if (record.constraint->GetEnabled() == value) {
        return;
    }

    record.constraint->SetEnabled(value);
    wake(record);
}

// The world is no body, so it always holds its end of a joint.
bool Joints3D::isHolding(const Record& record) const {
    const auto takesPart = [this](std::optional<BodyId> id) { return !id || getBody(id).IsInBroadPhase(); };
    return record.constraint->GetEnabled() && takesPart(record.first) && takesPart(record.second);
}

int Joints3D::getPriority(JointId id) const {
    return static_cast<int>(getRecord(id).constraint->GetConstraintPriority());
}

void Joints3D::setPriority(JointId id, int value) {
    getRecord(id).constraint->SetConstraintPriority(static_cast<JPH::uint32>(value));
}

// The solver hands each part of a constraint an impulse in the last collision step, so the force is the size of the impulses that hold the bodies in place over the time of that step, and the torque the size of those that hold their rotation. A joint that the articulations solved instead has the load that they held it with.
Joint3D::Load Joints3D::getLoad(JointId id, float subStep) const {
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
    case Joint3D::Type::Fixed: {
        const auto& fixed = dynamic_cast<const JPH::FixedConstraint&>(constraint);
        force = fixed.GetTotalLambdaPosition().Length();
        torque = fixed.GetTotalLambdaRotation().Length();
        break;
    }
    case Joint3D::Type::Point:
        force = dynamic_cast<const JPH::PointConstraint&>(constraint).GetTotalLambdaPosition().Length();
        break;
    case Joint3D::Type::Distance:
        force = std::abs(dynamic_cast<const JPH::DistanceConstraint&>(constraint).GetTotalLambdaPosition());
        break;
    case Joint3D::Type::Hinge: {
        const auto& hinge = dynamic_cast<const JPH::HingeConstraint&>(constraint);
        const JPH::Vector<2> rotation = hinge.GetTotalLambdaRotation();
        const float around = hinge.GetTotalLambdaRotationLimits() + hinge.GetTotalLambdaMotor();
        force = hinge.GetTotalLambdaPosition().Length();
        torque = std::sqrt(rotation[0] * rotation[0] + rotation[1] * rotation[1] + around * around);
        break;
    }
    case Joint3D::Type::Slider: {
        const auto& slider = dynamic_cast<const JPH::SliderConstraint&>(constraint);
        const JPH::Vector<2> position = slider.GetTotalLambdaPosition();
        const float along = slider.GetTotalLambdaPositionLimits() + slider.GetTotalLambdaMotor();
        force = std::sqrt(position[0] * position[0] + position[1] * position[1] + along * along);
        torque = slider.GetTotalLambdaRotation().Length();
        break;
    }
    case Joint3D::Type::Cone: {
        const auto& cone = dynamic_cast<const JPH::ConeConstraint&>(constraint);
        force = cone.GetTotalLambdaPosition().Length();
        torque = std::abs(cone.GetTotalLambdaRotation());
        break;
    }
    case Joint3D::Type::SwingTwist: {
        const auto& swing = dynamic_cast<const JPH::SwingTwistConstraint&>(constraint);
        const JPH::Vec3 turn(swing.GetTotalLambdaTwist(), swing.GetTotalLambdaSwingY(), swing.GetTotalLambdaSwingZ());
        force = swing.GetTotalLambdaPosition().Length();
        torque = (turn + swing.GetTotalLambdaMotor()).Length();
        break;
    }
    case Joint3D::Type::SixDof: {
        const auto& six = dynamic_cast<const JPH::SixDOFConstraint&>(constraint);
        force = (six.GetTotalLambdaPosition() + six.GetTotalLambdaMotorTranslation()).Length();
        torque = (six.GetTotalLambdaRotation() + six.GetTotalLambdaMotorRotation()).Length();
        break;
    }
    case Joint3D::Type::Path: {
        const auto& path = dynamic_cast<const JPH::PathConstraint&>(constraint);
        const JPH::Vector<2> position = path.GetTotalLambdaPosition();
        const float along = path.GetTotalLambdaPositionLimits() + path.GetTotalLambdaMotor();
        const JPH::Vector<2> hinge = path.GetTotalLambdaRotationHinge();
        force = std::sqrt(position[0] * position[0] + position[1] * position[1] + along * along);
        torque = std::sqrt(hinge[0] * hinge[0] + hinge[1] * hinge[1]) + path.GetTotalLambdaRotation().Length();
        break;
    }
    case Joint3D::Type::Gear:
        torque = std::abs(dynamic_cast<const JPH::GearConstraint&>(constraint).GetTotalLambda());
        break;
    case Joint3D::Type::RackAndPinion:
        torque = std::abs(dynamic_cast<const JPH::RackAndPinionConstraint&>(constraint).GetTotalLambda());
        break;
    case Joint3D::Type::Pulley:
        force = std::abs(dynamic_cast<const JPH::PulleyConstraint&>(constraint).GetTotalLambdaPosition());
        break;
    }

    return {.force = force / subStep, .torque = torque / subStep};
}

bool Joints3D::hasLimits(Joint3D::Type type) noexcept {
    return type == Joint3D::Type::Hinge || type == Joint3D::Type::Slider || type == Joint3D::Type::Distance || type == Joint3D::Type::SwingTwist || type == Joint3D::Type::Pulley;
}

bool Joints3D::hasFriction(Joint3D::Type type) noexcept {
    return type == Joint3D::Type::Hinge || type == Joint3D::Type::Slider || type == Joint3D::Type::SwingTwist || type == Joint3D::Type::Path;
}

float Joints3D::getLimit(const Record& record, bool lower) {
    const JPH::TwoBodyConstraint& constraint = *record.constraint;
    switch (record.type) {
    case Joint3D::Type::Hinge: {
        const auto& hinge = dynamic_cast<const JPH::HingeConstraint&>(constraint);
        return lower ? hinge.GetLimitsMin() : hinge.GetLimitsMax();
    }
    case Joint3D::Type::Slider: {
        const auto& slider = dynamic_cast<const JPH::SliderConstraint&>(constraint);
        return lower ? slider.GetLimitsMin() : slider.GetLimitsMax();
    }
    case Joint3D::Type::Distance: {
        const auto& distance = dynamic_cast<const JPH::DistanceConstraint&>(constraint);
        return lower ? distance.GetMinDistance() : distance.GetMaxDistance();
    }
    case Joint3D::Type::SwingTwist: {
        const auto& swing = dynamic_cast<const JPH::SwingTwistConstraint&>(constraint);
        return lower ? swing.GetTwistMinAngle() : swing.GetTwistMaxAngle();
    }
    default:
        break;
    }

    const auto& pulley = dynamic_cast<const JPH::PulleyConstraint&>(constraint);
    return lower ? pulley.GetMinLength() : pulley.GetMaxLength();
}

float Joints3D::getFriction(const Record& record) {
    const JPH::TwoBodyConstraint& constraint = *record.constraint;
    switch (record.type) {
    case Joint3D::Type::Hinge:
        return dynamic_cast<const JPH::HingeConstraint&>(constraint).GetMaxFrictionTorque();
    case Joint3D::Type::Slider:
        return dynamic_cast<const JPH::SliderConstraint&>(constraint).GetMaxFrictionForce();
    case Joint3D::Type::SwingTwist:
        return dynamic_cast<const JPH::SwingTwistConstraint&>(constraint).GetMaxFrictionTorque();
    default:
        break;
    }

    return dynamic_cast<const JPH::PathConstraint&>(constraint).GetMaxFrictionForce();
}

float Joints3D::getValue(JointId id, Joint3D::Value which) const {
    const Record& record = getRecord(id);
    const JPH::TwoBodyConstraint& constraint = *record.constraint;
    switch (which) {
    case Joint3D::Value::Lower:
        return getLimit(record, true);
    case Joint3D::Value::Upper:
        return getLimit(record, false);
    case Joint3D::Value::Friction:
        return getFriction(record);
    case Joint3D::Value::HalfConeAngle:
        return record.halfConeAngle;
    case Joint3D::Value::PlaneHalfConeAngle:
        return dynamic_cast<const JPH::SwingTwistConstraint&>(constraint).GetPlaneHalfConeAngle();
    case Joint3D::Value::Ratio:
        return record.ratio;
    case Joint3D::Value::Angle:
        return dynamic_cast<const JPH::HingeConstraint&>(constraint).GetCurrentAngle();
    case Joint3D::Value::Position:
        return dynamic_cast<const JPH::SliderConstraint&>(constraint).GetCurrentPosition();
    case Joint3D::Value::Length: {
        const JPH::RVec3 first = constraint.GetBody1()->GetCenterOfMassTransform() * constraint.GetConstraintToBody1Matrix().GetTranslation();
        const JPH::RVec3 second = constraint.GetBody2()->GetCenterOfMassTransform() * constraint.GetConstraintToBody2Matrix().GetTranslation();
        return JPH::Vec3(second - first).Length();
    }
    case Joint3D::Value::Fraction:
        break;
    }

    const auto& path = dynamic_cast<const JPH::PathConstraint&>(constraint);
    return path.GetPathFraction() / path.GetPath()->GetPathMaxFraction();
}

void Joints3D::applyFriction(const Record& record, float value) {
    JPH::TwoBodyConstraint& constraint = *record.constraint;
    switch (record.type) {
    case Joint3D::Type::Hinge:
        dynamic_cast<JPH::HingeConstraint&>(constraint).SetMaxFrictionTorque(value);
        return;
    case Joint3D::Type::Slider:
        dynamic_cast<JPH::SliderConstraint&>(constraint).SetMaxFrictionForce(value);
        return;
    case Joint3D::Type::SwingTwist:
        dynamic_cast<JPH::SwingTwistConstraint&>(constraint).SetMaxFrictionTorque(value);
        return;
    default:
        dynamic_cast<JPH::PathConstraint&>(constraint).SetMaxFrictionForce(value);
        return;
    }
}

void Joints3D::applyConeAngle(Record& record, float value) {
    record.halfConeAngle = value;
    if (record.type == Joint3D::Type::Cone) {
        dynamic_cast<JPH::ConeConstraint&>(*record.constraint).SetHalfConeAngle(value);
    } else {
        dynamic_cast<JPH::SwingTwistConstraint&>(*record.constraint).SetNormalHalfConeAngle(value);
    }
}

void Joints3D::setValue(JointId id, Joint3D::Value which, float value) {
    Record& record = getRecord(id);
    switch (which) {
    case Joint3D::Value::Friction:
        applyFriction(record, value);
        break;
    case Joint3D::Value::HalfConeAngle:
        applyConeAngle(record, value);
        break;
    case Joint3D::Value::PlaneHalfConeAngle:
        dynamic_cast<JPH::SwingTwistConstraint&>(*record.constraint).SetPlaneHalfConeAngle(value);
        break;
    default:
        return;
    }

    if (which != Joint3D::Value::Friction) {
        applyMotor(record, Joint3D::MotorSlot::Main);
    }

    wake(record);
}

void Joints3D::applyLimits(const Record& record, float lower, float upper) {
    JPH::TwoBodyConstraint& constraint = *record.constraint;
    switch (record.type) {
    case Joint3D::Type::Hinge:
        dynamic_cast<JPH::HingeConstraint&>(constraint).SetLimits(lower, upper);
        break;
    case Joint3D::Type::Slider:
        dynamic_cast<JPH::SliderConstraint&>(constraint).SetLimits(lower, upper);
        break;
    case Joint3D::Type::Distance:
        dynamic_cast<JPH::DistanceConstraint&>(constraint).SetDistance(lower, upper);
        break;
    case Joint3D::Type::SwingTwist: {
        // Jolt takes the two ends one after the other and needs them in order after each, so a range past the old one moves its upper end first.
        auto& swing = dynamic_cast<JPH::SwingTwistConstraint&>(constraint);
        if (lower > swing.GetTwistMaxAngle()) {
            swing.SetTwistMaxAngle(upper);
        }

        swing.SetTwistMinAngle(lower);
        swing.SetTwistMaxAngle(upper);
        break;
    }
    default:
        dynamic_cast<JPH::PulleyConstraint&>(constraint).SetLength(lower, upper);
        break;
    }
}

// Jolt keeps the target of a motor within the limits that the joint has when the target comes, so new limits set it again.
void Joints3D::setLimits(JointId id, float lower, float upper) {
    Record& record = getRecord(id);
    applyLimits(record, lower, upper);
    applyMotor(record, Joint3D::MotorSlot::Main);
    wake(record);
}

// The id of a joint holds its place plus one in its low half and the generation of the place in its high half, as a handle of the plugin contract does, so no id of a joint is 0.
Joints3D::JointId Joints3D::idOf(std::size_t index) const noexcept {
    return (static_cast<JointId>(records[index].generation) << kIndexBits) | static_cast<JointId>(index + 1);
}

std::size_t Joints3D::indexOf(JointId id) noexcept {
    return static_cast<std::size_t>((id & kIndexMask) - 1);
}

// Jolt holds the body of a joint to the world as its second body, against the world as its first.
void Joints3D::readRows(BodyId body, std::vector<Simulation3D::JointRow>& rows) const {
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

void Joints3D::markSolved(JointId id, const Simulation3D::Forces& load) {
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
void Joints3D::beginStep(float seconds) {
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

void Joints3D::endStep() {
    for (Record& record : records) {
        if (record.leftOut) {
            record.constraint->SetEnabled(true);
            record.leftOut = false;
            record.solvedNext = false;
        }
    }
}

// The world is a body of Jolt too, whose id is the invalid one, so the body of a joint to the world is its second.
void Joints3D::followCenter(BodyId body, JPH::Vec3Arg moved) {
    if (moved == JPH::Vec3::sZero()) {
        return;
    }

    for (const Record& record : records) {
        if (record.constraint != nullptr && (record.first == body || record.second == body)) {
            record.constraint->NotifyShapeChanged(Converter3D::toJoltBody(body), moved);
        }
    }
}

Joints3D::Settings Joints3D::readSettings(const Record& record) {
    const JPH::TwoBodyConstraint& constraint = *record.constraint;
    Settings settings{
        .priority = static_cast<int>(constraint.GetConstraintPriority()),
        .halfConeAngle = record.halfConeAngle,
        .limitSpring = record.limitSpring,
        .main = record.main,
        .swing = record.swing,
        .axes = record.axes,
        .targetRotation = record.targetRotation,
        .targetAngularVelocity = record.targetAngularVelocity,
        .points = {Converter3D::fromJolt(constraint.GetConstraintToBody1Matrix().GetTranslation()), Converter3D::fromJolt(constraint.GetConstraintToBody2Matrix().GetTranslation())},
        .solvedLoad = record.solvedLoad,
    };

    if (hasLimits(record.type)) {
        settings.lower = getLimit(record, true);
        settings.upper = getLimit(record, false);
    }

    if (hasFriction(record.type)) {
        settings.friction = getFriction(record);
    }

    if (record.type == Joint3D::Type::SwingTwist) {
        settings.planeHalfConeAngle = dynamic_cast<const JPH::SwingTwistConstraint&>(constraint).GetPlaneHalfConeAngle();
    }

    if (record.type == Joint3D::Type::Pulley) {
        const auto& pulley = dynamic_cast<const JPH::PulleyConstraint&>(constraint);
        settings.fixedPoints = {Converter3D::fromJolt(pulley.GetFixedPosition1()), Converter3D::fromJolt(pulley.GetFixedPosition2())};
    }

    return settings;
}

void Joints3D::applySettings(Record& record, const Settings& settings) {
    record.limitSpring = settings.limitSpring;
    record.main = settings.main;
    record.swing = settings.swing;
    record.axes = settings.axes;
    record.targetRotation = settings.targetRotation;
    record.targetAngularVelocity = settings.targetAngularVelocity;
    record.solvedLoad = settings.solvedLoad;

    JPH::TwoBodyConstraint& constraint = *record.constraint;
    constraint.SetConstraintPriority(static_cast<JPH::uint32>(settings.priority));
    if (hasLimits(record.type)) {
        applyLimits(record, settings.lower, settings.upper);
    }

    if (hasFriction(record.type)) {
        applyFriction(record, settings.friction);
    }

    applyLimitSpring(record);
    tuneMotors(record);
    placePoint(constraint, *constraint.GetBody1(), constraint.GetConstraintToBody1Matrix().GetTranslation(), Converter3D::toJolt(settings.points[0]));
    placePoint(constraint, *constraint.GetBody2(), constraint.GetConstraintToBody2Matrix().GetTranslation(), Converter3D::toJolt(settings.points[1]));
    switch (record.type) {
    case Joint3D::Type::Cone:
        applyConeAngle(record, settings.halfConeAngle);
        return;
    case Joint3D::Type::SwingTwist:
        applyConeAngle(record, settings.halfConeAngle);
        dynamic_cast<JPH::SwingTwistConstraint&>(constraint).SetPlaneHalfConeAngle(settings.planeHalfConeAngle);
        return;
    case Joint3D::Type::SixDof:
        applyAxisLimits(record);
        for (std::size_t index = 0; index < record.axes.size(); ++index) {
            applyAxis(record, index);
        }

        return;
    case Joint3D::Type::Pulley:
        dynamic_cast<JPH::PulleyConstraint&>(constraint).SetFixedPositions(Converter3D::toJolt(settings.fixedPoints[0]), Converter3D::toJolt(settings.fixedPoints[1]));
        return;
    default:
        return;
    }
}

// Jolt moves the point of a constraint by a difference alone, so it goes to zero first, from where it reaches any place exactly.
void Joints3D::placePoint(JPH::TwoBodyConstraint& constraint, const JPH::Body& body, JPH::Vec3Arg current, JPH::Vec3Arg wanted) {
    if (current != wanted) {
        constraint.NotifyShapeChanged(body.GetID(), current);
        constraint.NotifyShapeChanged(body.GetID(), -wanted);
    }
}

void Joints3D::saveSettings(JPH::StreamOut& stream) const {
    for (const Record& record : records) {
        if (record.constraint != nullptr) {
            stream.Write(readSettings(record));
        }
    }
}

void Joints3D::restoreSettings(JPH::StreamIn& stream) {
    for (Record& record : records) {
        if (record.constraint != nullptr) {
            Settings settings;
            stream.Read(settings);
            applySettings(record, settings);
        }
    }
}

void Joints3D::hashLayout(JPH::StreamOut& hash) const {
    for (std::size_t index = 0; index < records.size(); ++index) {
        const Record& record = records[index];
        if (record.constraint != nullptr) {
            hash.Write(idOf(index));
            hash.Write(record.type);
            hash.Write(record.first);
            hash.Write(record.second.value_or(record.first));
        }
    }
}

void Joints3D::tuneMotors(const Record& record) {
    JPH::TwoBodyConstraint& constraint = *record.constraint;
    switch (record.type) {
    case Joint3D::Type::Hinge:
        dynamic_cast<JPH::HingeConstraint&>(constraint).GetMotorSettings() = toJolt(record.main);
        return;
    case Joint3D::Type::Slider:
        dynamic_cast<JPH::SliderConstraint&>(constraint).GetMotorSettings() = toJolt(record.main);
        return;
    case Joint3D::Type::Path:
        dynamic_cast<JPH::PathConstraint&>(constraint).GetPositionMotorSettings() = toJolt(record.main);
        return;
    case Joint3D::Type::SwingTwist: {
        auto& swing = dynamic_cast<JPH::SwingTwistConstraint&>(constraint);
        swing.GetTwistMotorSettings() = toJolt(record.main);
        swing.GetSwingMotorSettings() = toJolt(record.swing);
        return;
    }
    case Joint3D::Type::SixDof: {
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

bool Joints3D::isRigid(const Joint3D::Spring& spring) noexcept {
    return spring.mode == Joint3D::SpringMode::Frequency ? spring.frequency <= 0.0F : spring.stiffness <= 0.0F;
}

std::optional<Joint3D::Spring> Joints3D::softOf(const Joint3D::Spring& spring) noexcept {
    return isRigid(spring) ? std::nullopt : std::optional(spring);
}

void Joints3D::addRows(const Record& record, JointRows3D& reader) {
    switch (record.type) {
    case Joint3D::Type::Fixed:
        reader.lockPoint();
        reader.lockTurn();
        return;
    case Joint3D::Type::Point:
        reader.lockPoint();
        return;
    case Joint3D::Type::Cone:
        reader.lockPoint();
        reader.limitCone(record.halfConeAngle);
        return;
    case Joint3D::Type::SwingTwist:
        addSwingTwistRows(record, reader);
        return;
    case Joint3D::Type::Distance: {
        const auto& distance = dynamic_cast<const JPH::DistanceConstraint&>(*record.constraint);
        reader.limitLength(distance.GetMinDistance(), distance.GetMaxDistance(), softOf(record.limitSpring));
        return;
    }
    case Joint3D::Type::Hinge:
        addHingeRows(record, reader);
        return;
    case Joint3D::Type::Slider:
        addSliderRows(record, reader);
        return;
    case Joint3D::Type::SixDof:
        addSixDofRows(record, reader);
        return;
    case Joint3D::Type::Path:
        addPathRows(record, reader);
        return;
    case Joint3D::Type::Gear:
        addGearRows(record, reader);
        return;
    case Joint3D::Type::RackAndPinion:
        addRackRows(record, reader);
        return;
    case Joint3D::Type::Pulley:
        addPulleyRows(record, reader);
        return;
    }
}

void Joints3D::addMotorRow(JointRows3D& reader, const JointRows3D::Part& first, const JointRows3D::Part& second, const Joint3D::Motor& motor, float velocity, float depth, float friction) {
    const float most = second.turn ? motor.maxTorque : motor.maxForce;
    switch (motor.state) {
    case Joint3D::MotorState::Velocity:
        reader.add(first, second, 0.0F, velocity, -most, most);
        return;
    case Joint3D::MotorState::Position:
        reader.add(first, second, depth, velocity, -most, most, motor.spring);
        return;
    case Joint3D::MotorState::Off:
        if (friction > 0.0F) {
            reader.add(first, second, 0.0F, 0.0F, -friction, friction);
        }

        return;
    }
}

// A free move and a fixed one are limits too, the widest ones and the ones of a single place.
MotorAim3D::Limits Joints3D::limitsOf(const Joint3D::AxisSettings& settings) noexcept {
    switch (settings.mode) {
    case Joint3D::AxisMode::Fixed:
        return {};
    case Joint3D::AxisMode::Limited:
        return {.lower = settings.lower, .upper = settings.upper, .soft = !isRigid(settings.limitSpring)};
    case Joint3D::AxisMode::Free:
        break;
    }

    return {.lower = -FLT_MAX, .upper = FLT_MAX};
}

MotorAim3D::Limits Joints3D::limitsOf(const Record& record) {
    return {.lower = getLimit(record, true), .upper = getLimit(record, false), .soft = !isRigid(record.limitSpring)};
}

// The solver works on a motor and on the limits of its joint one after the other and adds up what they push over the steps, so every motor aims within the limits before the step.
void Joints3D::aimMotors(const Record& record, float seconds) {
    switch (record.type) {
    case Joint3D::Type::Hinge:
        aimHinge(record, seconds);
        return;
    case Joint3D::Type::Slider:
        aimSlider(record, seconds);
        return;
    case Joint3D::Type::SwingTwist:
        aimSwingTwist(record, seconds);
        return;
    case Joint3D::Type::SixDof:
        aimSixDof(record, seconds);
        return;
    case Joint3D::Type::Path:
        aimPath(record);
        return;
    default:
        return;
    }
}

void Joints3D::aimHinge(const Record& record, float seconds) {
    auto& hinge = dynamic_cast<JPH::HingeConstraint&>(*record.constraint);
    if (!hinge.HasLimits() || record.main.state == Joint3D::MotorState::Off) {
        return;
    }

    const MotorAim3D::Limits limits = limitsOf(record);
    const float angle = hinge.GetCurrentAngle();
    const std::optional<float> speed = MotorAim3D::boundSpeed(record.main.targetVelocity, angle, limits, seconds);
    hinge.SetTargetAngularVelocity(speed.value_or(0.0F));
    hinge.SetTargetAngle(MotorAim3D::boundAngle(record.main.targetPosition, angle, limits));
    hinge.SetMotorState(aimedState(record.main, speed));
}

void Joints3D::aimSlider(const Record& record, float seconds) {
    auto& slider = dynamic_cast<JPH::SliderConstraint&>(*record.constraint);
    if (!slider.HasLimits() || record.main.state == Joint3D::MotorState::Off) {
        return;
    }

    const std::optional<float> speed = MotorAim3D::boundSpeed(record.main.targetVelocity, slider.GetCurrentPosition(), limitsOf(record), seconds);
    slider.SetTargetVelocity(speed.value_or(0.0F));
    slider.SetMotorState(aimedState(record.main, speed));
}

// The end of a path that does not loop stops its body as a limit does, and the path knows where the body stood as the last step began.
void Joints3D::aimPath(const Record& record) {
    auto& path = dynamic_cast<JPH::PathConstraint&>(*record.constraint);
    if (path.GetPath()->IsLooping() || record.main.state == Joint3D::MotorState::Off) {
        return;
    }

    const float speed = record.main.targetVelocity;
    const bool ended = speed < 0.0F ? path.GetPathFraction() <= 0.0F : path.GetPathFraction() >= path.GetPath()->GetPathMaxFraction();
    path.SetTargetVelocity(ended ? 0.0F : speed);
}

void Joints3D::aimSwingTwist(const Record& record, float seconds) {
    if (record.main.state == Joint3D::MotorState::Off && record.swing.state == Joint3D::MotorState::Off) {
        return;
    }

    auto& swing = dynamic_cast<JPH::SwingTwistConstraint&>(*record.constraint);
    const math::Quat relative = frameBetween(*record.constraint).rotation;
    const MotorAim3D::Limits twist = limitsOf(record);
    math::Vec3 spin = Converter3D::fromJolt(toSwingTwistSpace(record.targetAngularVelocity));
    spin.x = MotorAim3D::boundSpeed(spin.x, relative.getTwistAngle(math::Vec3::right()), twist, seconds).value_or(0.0F);
    spin = MotorAim3D::boundSwing(spin, relative, swing.GetPlaneHalfConeAngle(), swing.GetNormalHalfConeAngle(), seconds);
    swing.SetTargetAngularVelocityCS(Converter3D::toJolt(spin));
    swing.SetTargetOrientationCS(Converter3D::toJolt(MotorAim3D::boundTwist(Converter3D::fromJolt(toSwingTwistSpace(record.targetRotation)), relative, twist)));
}

void Joints3D::aimSixDof(const Record& record, float seconds) {
    const auto isOff = [](const Joint3D::AxisSettings& settings) { return settings.motor.state == Joint3D::MotorState::Off; };
    if (std::ranges::all_of(record.axes, isOff)) {
        return;
    }

    auto& six = dynamic_cast<JPH::SixDOFConstraint&>(*record.constraint);
    const Frame frame = frameBetween(*record.constraint);
    const std::array<float, 3> moves{frame.move.x, frame.move.y, frame.move.z};
    std::array<float, 3> speeds{};
    std::array<float, 3> targets{};
    for (std::size_t index = 0; index < moves.size(); ++index) {
        const Joint3D::AxisSettings& settings = record.axes[index];
        const MotorAim3D::Limits limits = limitsOf(settings);
        const std::optional<float> speed = MotorAim3D::boundSpeed(settings.motor.targetVelocity, moves[index], limits, seconds);
        speeds[index] = speed.value_or(0.0F);
        targets[index] = MotorAim3D::boundTarget(settings.motor.targetPosition, limits);
        six.SetMotorState(static_cast<JPH::SixDOFConstraintSettings::EAxis>(index), aimedState(settings.motor, speed));
    }

    const MotorAim3D::Limits twist = limitsOf(record.axes[3]);
    math::Vec3 spin = Converter3D::fromJolt(gatherTargets(record, 3, true));
    spin.x = twist.soft ? spin.x : MotorAim3D::boundSpeed(spin.x, frame.rotation.getTwistAngle(math::Vec3::right()), twist, seconds).value_or(0.0F);
    spin = MotorAim3D::boundSwing(spin, frame.rotation, swingOf(record.axes[4]), swingOf(record.axes[5]), seconds);
    six.SetTargetVelocityCS(JPH::Vec3(speeds[0], speeds[1], speeds[2]));
    six.SetTargetPositionCS(JPH::Vec3(targets[0], targets[1], targets[2]));
    six.SetTargetAngularVelocityCS(Converter3D::toJolt(spin));
    six.SetTargetOrientationCS(Converter3D::toJolt(MotorAim3D::boundTwist(record.targetRotation, frame.rotation, twist)));
}

JPH::EMotorState Joints3D::aimedState(const Joint3D::Motor& motor, const std::optional<float>& speed) noexcept {
    return motor.state == Joint3D::MotorState::Velocity && !speed ? JPH::EMotorState::Off : toJolt(motor.state);
}

Joints3D::Frame Joints3D::frameBetween(const JPH::TwoBodyConstraint& constraint) {
    const JPH::RMat44 first = constraint.GetBody1()->GetCenterOfMassTransform() * constraint.GetConstraintToBody1Matrix();
    const JPH::RMat44 second = constraint.GetBody2()->GetCenterOfMassTransform() * constraint.GetConstraintToBody2Matrix();
    const JPH::Quat turn = first.GetQuaternion();
    const JPH::Vec3 between(second.GetTranslation() - first.GetTranslation());
    return {.rotation = Converter3D::fromJolt((turn.Conjugated() * second.GetQuaternion()).Normalized()), .move = Converter3D::fromJolt(turn.Conjugated() * between)};
}

// The turn left to the target is twice the vector part of the rotation that takes the frame there, which keeps its sign however far the frame stands from the target.
std::array<float, 3> Joints3D::turnsTo(const math::Quat& relative, const math::Quat& target, unsigned axes) {
    const JPH::Quat current = Converter3D::toJolt(relative);
    const JPH::Quat toward = Converter3D::toJolt(target);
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

void Joints3D::addHingeRows(const Record& record, JointRows3D& reader) {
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

void Joints3D::addSliderRows(const Record& record, JointRows3D& reader) {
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
void Joints3D::addSwingTwistRows(const Record& record, JointRows3D& reader) {
    const auto& swing = dynamic_cast<const JPH::SwingTwistConstraint&>(*record.constraint);
    const math::Quat target = MotorAim3D::boundTwist(Converter3D::fromJolt(swing.GetTargetOrientationCS()), reader.getRelative(), limitsOf(record));
    const std::array<float, 3> turns = turnsTo(reader.getRelative(), target, 0b111U);
    const math::Vec3 velocity = Converter3D::fromJolt(swing.GetTargetAngularVelocityCS());
    const std::array<float, 3> velocities{velocity.x, velocity.y, velocity.z};
    const float friction = swing.GetMaxFrictionTorque();
    for (int index = 0; index < 3; ++index) {
        const Joint3D::Motor& motor = index == 0 ? record.main : record.swing;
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
float Joints3D::swingOf(const Joint3D::AxisSettings& settings) noexcept {
    if (settings.mode == Joint3D::AxisMode::Fixed) {
        return 0.0F;
    }

    if (settings.mode == Joint3D::AxisMode::Limited && isRigid(settings.limitSpring)) {
        return std::clamp(settings.upper, 0.0F, JPH::JPH_PI);
    }

    return JPH::JPH_PI;
}

// The moves of a six degrees of freedom joint lock or stay within their limits along the axes of its frame, and its turns lock together, or twist around its axis and swing within the ellipse of their limits as a swing twist joint does.
void Joints3D::addSixDofRows(const Record& record, JointRows3D& reader) {
    addSixDofMotorRows(record, dynamic_cast<const JPH::SixDOFConstraint&>(*record.constraint), reader);
    for (int index = 0; index < 3; ++index) {
        const Joint3D::AxisSettings& settings = record.axes[static_cast<std::size_t>(index)];
        const math::Vec3 axis = reader.getAxis(index);
        if (settings.mode == Joint3D::AxisMode::Fixed) {
            reader.lockMove(axis);
        } else if (settings.mode == Joint3D::AxisMode::Limited) {
            reader.limitMove(axis, reader.getMove(axis), settings.lower, settings.upper, softOf(settings.limitSpring));
        }
    }

    const bool fixedTurns = std::ranges::all_of(record.axes.begin() + 3, record.axes.end(), [](const Joint3D::AxisSettings& settings) { return settings.mode == Joint3D::AxisMode::Fixed; });
    if (fixedTurns) {
        reader.lockTurn();
    } else {
        const Joint3D::AxisSettings& twist = record.axes[3];
        if (twist.mode == Joint3D::AxisMode::Fixed) {
            reader.limitTurn(reader.getAxis(0), reader.getTwist(), 0.0F, 0.0F);
        } else if (twist.mode == Joint3D::AxisMode::Limited && isRigid(twist.limitSpring)) {
            reader.limitTurn(reader.getAxis(0), reader.getTwist(), twist.lower, twist.upper);
        }

        reader.limitSwing(swingOf(record.axes[4]), swingOf(record.axes[5]));
    }
}

// The motors of the moves drive along the axes of the frame of the first body, those of the turns around the axes of the frame of the second, and a fixed axis takes no motor and no friction. The turns that a motor of position drives close only their own part of the turn to the target rotation.
void Joints3D::addSixDofMotorRows(const Record& record, const JPH::SixDOFConstraint& six, JointRows3D& reader) {
    for (std::size_t index = 0; index < 3; ++index) {
        const Joint3D::AxisSettings& settings = record.axes[index];
        const math::Vec3 axis = reader.getAxis(static_cast<int>(index));
        if (settings.mode != Joint3D::AxisMode::Fixed) {
            const float target = MotorAim3D::boundTarget(settings.motor.targetPosition, limitsOf(settings));
            addMotorRow(reader, reader.getFirstPart(false, axis), reader.getSecondPart(false, axis), settings.motor, settings.motor.targetVelocity, target - reader.getMove(axis), settings.friction);
        }
    }

    unsigned driven = 0U;
    for (std::size_t index = 0; index < 3; ++index) {
        if (record.axes[index + 3].motor.state == Joint3D::MotorState::Position) {
            driven |= 1U << index;
        }
    }

    const math::Quat target = MotorAim3D::boundTwist(Converter3D::fromJolt(six.GetTargetOrientationCS()), reader.getRelative(), limitsOf(record.axes[3]));
    const std::array<float, 3> turns = turnsTo(reader.getRelative(), target, driven);
    for (std::size_t index = 0; index < 3; ++index) {
        const Joint3D::AxisSettings& settings = record.axes[index + 3];
        if (settings.mode != Joint3D::AxisMode::Fixed) {
            const math::Vec3 axis = reader.getSecondAxis(static_cast<int>(index));
            addMotorRow(reader, reader.getFirstPart(true, axis), reader.getSecondPart(true, axis), settings.motor, settings.motor.targetVelocity, turns[index], settings.friction);
        }
    }
}

// The motor drives the second body along the tangent toward its share of the path, whose distance the world measures in that share. The point of the body stays on the path where the path comes closest to it, as the world finds it: two rows across the path hold it there, with the point of the first body under it, the ends of a path that does not loop stop it, and its turn follows the rotation of the joint.
void Joints3D::addPathRows(const Record& record, JointRows3D& reader) {
    const auto& constraint = dynamic_cast<const JPH::PathConstraint&>(*record.constraint);
    const JPH::PathConstraintPath& path = *constraint.GetPath();
    const math::Quat& rotation = reader.getFirstRotation();
    const math::Vec3 point = reader.getSecondPoint();
    const JPH::Vec3 local = Converter3D::toJolt(rotation.getInverse().rotate(point - reader.getFirstPoint()));
    const float fraction = path.GetClosestPoint(local, constraint.GetPathFraction());
    JPH::Vec3 onPath;
    JPH::Vec3 tangent;
    JPH::Vec3 normal;
    JPH::Vec3 binormal;
    path.GetPointOnPath(fraction, onPath, tangent, normal, binormal);

    const math::Vec3 along = rotation.rotate(Converter3D::fromJolt(tangent));
    const math::Vec3 up = rotation.rotate(Converter3D::fromJolt(normal));
    const math::Vec3 side = rotation.rotate(Converter3D::fromJolt(binormal));
    const math::Vec3 away = point - (reader.getFirstPoint() + rotation.rotate(Converter3D::fromJolt(onPath)));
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
    case Joint3D::PathRotation::Free:
        break;
    case Joint3D::PathRotation::AroundTangent:
        reader.lockAxes(along, reader.getSecondAxis(0), up, side);
        break;
    case Joint3D::PathRotation::AroundNormal:
        reader.lockAxes(up, reader.getSecondAxis(2), along, side);
        break;
    case Joint3D::PathRotation::AroundBinormal:
        reader.lockAxes(side, reader.getSecondAxis(1), along, up);
        break;
    case Joint3D::PathRotation::WithPath:
        reader.lockTurnAt(frameOf(tangent, normal, binormal));
        break;
    case Joint3D::PathRotation::Fixed: {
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
math::Quat Joints3D::frameOf(JPH::Vec3 tangent, JPH::Vec3 normal, JPH::Vec3 binormal) {
    const JPH::Mat44 frame(JPH::Vec4(tangent, 0.0F), JPH::Vec4(binormal, 0.0F), JPH::Vec4(normal, 0.0F), JPH::Vec4(0.0F, 0.0F, 0.0F, 1.0F));
    return Converter3D::fromJolt(frame.GetQuaternion());
}

// A gear turns its first body `ratio` times for each turn of its second, so the turn of the first around its axis and `ratio` times the turn of the second around its own add up to nothing, and the angles of the hinges that the gear follows tell how far the two drifted, as the world measures them.
void Joints3D::addGearRows(const Record& record, JointRows3D& reader) {
    const float ratio = record.ratio;
    const float first = dynamic_cast<const JPH::HingeConstraint&>(*record.parts[0]).GetCurrentAngle();
    const float second = dynamic_cast<const JPH::HingeConstraint&>(*record.parts[1]).GetCurrentAngle();
    const float drift = JPH::CenterAngleAroundZero(std::fmod(first + ratio * second, 2.0F * JPH::JPH_PI));
    const float infinite = std::numeric_limits<float>::infinity();
    reader.add(reader.getFirstPart(true, -reader.getAxis(0)), reader.getSecondPart(true, reader.getSecondAxis(0) * ratio), -drift, 0.0F, -infinite, infinite);
}

// A rack and pinion turns its pinion, the first body, around its axis by `ratio` radians for each meter that its rack, the second body, moves along its own axis, which moves the center of mass of the rack, and the angle of the hinge and the position of the slider that it follows tell how far the two drifted, as the world measures them.
void Joints3D::addRackRows(const Record& record, JointRows3D& reader) {
    const float ratio = record.ratio;
    const float angle = dynamic_cast<const JPH::HingeConstraint&>(*record.parts[0]).GetCurrentAngle();
    const float position = dynamic_cast<const JPH::SliderConstraint&>(*record.parts[1]).GetCurrentPosition();
    const float drift = JPH::CenterAngleAroundZero(std::fmod(angle - ratio * position, 2.0F * JPH::JPH_PI));
    const JointRows3D::Part rack{.direction = reader.getSecondAxis(0) * -ratio, .point = reader.getSecondCenter()};
    const float infinite = std::numeric_limits<float>::infinity();
    reader.add(reader.getFirstPart(true, -reader.getAxis(0)), rack, -drift, 0.0F, -infinite, infinite);
}

// A pulley keeps the length of its first rope and `ratio` times the length of its second between its limits, where each rope runs from its fixed point to the point of its body, or hangs straight down while the two meet, as the world measures them.
void Joints3D::addPulleyRows(const Record& record, JointRows3D& reader) {
    const auto& pulley = dynamic_cast<const JPH::PulleyConstraint&>(*record.constraint);
    const float ratio = record.ratio;
    const math::Vec3 firstRope = reader.getFirstPoint() - Converter3D::fromJolt(pulley.GetFixedPosition1());
    const math::Vec3 secondRope = reader.getSecondPoint() - Converter3D::fromJolt(pulley.GetFixedPosition2());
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

Joint3D::Spring Joints3D::getLimitSpring(JointId id) const {
    return getRecord(id).limitSpring;
}

void Joints3D::applyLimitSpring(const Record& record) {
    JPH::TwoBodyConstraint& constraint = *record.constraint;
    switch (record.type) {
    case Joint3D::Type::Hinge:
        dynamic_cast<JPH::HingeConstraint&>(constraint).SetLimitsSpringSettings(toJolt(record.limitSpring));
        return;
    case Joint3D::Type::Slider:
        dynamic_cast<JPH::SliderConstraint&>(constraint).SetLimitsSpringSettings(toJolt(record.limitSpring));
        return;
    case Joint3D::Type::Distance:
        dynamic_cast<JPH::DistanceConstraint&>(constraint).SetLimitsSpringSettings(toJolt(record.limitSpring));
        return;
    default:
        return;
    }
}

void Joints3D::setLimitSpring(JointId id, const Joint3D::Spring& value) {
    Record& record = getRecord(id);
    record.limitSpring = value;
    applyLimitSpring(record);
    wake(record);
}

Joint3D::Motor Joints3D::getMotor(JointId id, Joint3D::MotorSlot slot) const {
    const Record& record = getRecord(id);
    switch (slot) {
    case Joint3D::MotorSlot::Main:
        return record.main;
    case Joint3D::MotorSlot::Swing:
        return record.swing;
    default:
        return record.axes[static_cast<std::size_t>(slot) - static_cast<std::size_t>(Joint3D::MotorSlot::X)].motor;
    }
}

void Joints3D::setMotor(JointId id, Joint3D::MotorSlot slot, const Joint3D::Motor& value) {
    Record& record = getRecord(id);
    switch (slot) {
    case Joint3D::MotorSlot::Main:
        record.main = value;
        break;
    case Joint3D::MotorSlot::Swing:
        record.swing = value;
        break;
    default:
        record.axes[static_cast<std::size_t>(slot) - static_cast<std::size_t>(Joint3D::MotorSlot::X)].motor = value;
        break;
    }

    applyMotor(record, slot);
    wake(record);
}

// A motor of position on a path drives toward its share of the path, and the targets of six degrees of freedom gather the targets of the motors of its axes.
void Joints3D::applyMotor(Record& record, Joint3D::MotorSlot slot) {
    tuneMotors(record);
    JPH::TwoBodyConstraint& constraint = *record.constraint;
    switch (record.type) {
    case Joint3D::Type::Hinge: {
        if (slot != Joint3D::MotorSlot::Main) {
            return;
        }

        auto& hinge = dynamic_cast<JPH::HingeConstraint&>(constraint);
        hinge.SetTargetAngularVelocity(record.main.targetVelocity);
        hinge.SetTargetAngle(hinge.HasLimits() ? record.main.targetPosition : std::remainder(record.main.targetPosition, 2.0F * JPH::JPH_PI));
        hinge.SetMotorState(toJolt(record.main.state));
        return;
    }
    case Joint3D::Type::Slider: {
        if (slot != Joint3D::MotorSlot::Main) {
            return;
        }

        auto& slider = dynamic_cast<JPH::SliderConstraint&>(constraint);
        slider.SetTargetVelocity(record.main.targetVelocity);
        slider.SetTargetPosition(record.main.targetPosition);
        slider.SetMotorState(toJolt(record.main.state));
        return;
    }
    case Joint3D::Type::Path: {
        if (slot != Joint3D::MotorSlot::Main) {
            return;
        }

        auto& path = dynamic_cast<JPH::PathConstraint&>(constraint);
        path.SetTargetVelocity(record.main.targetVelocity);
        path.SetTargetPathFraction(record.main.targetPosition * path.GetPath()->GetPathMaxFraction());
        path.SetPositionMotorState(toJolt(record.main.state));
        return;
    }
    case Joint3D::Type::SwingTwist: {
        auto& swing = dynamic_cast<JPH::SwingTwistConstraint&>(constraint);
        swing.SetTargetOrientationCS(toSwingTwistSpace(record.targetRotation));
        swing.SetTargetAngularVelocityCS(toSwingTwistSpace(record.targetAngularVelocity));
        swing.SetTwistMotorState(toJolt(record.main.state));
        swing.SetSwingMotorState(toJolt(record.swing.state));
        return;
    }
    case Joint3D::Type::SixDof: {
        if (slot == Joint3D::MotorSlot::Main || slot == Joint3D::MotorSlot::Swing) {
            return;
        }

        auto& six = dynamic_cast<JPH::SixDOFConstraint&>(constraint);
        const std::size_t index = static_cast<std::size_t>(slot) - static_cast<std::size_t>(Joint3D::MotorSlot::X);
        const auto axis = static_cast<JPH::SixDOFConstraintSettings::EAxis>(index);
        six.SetTargetVelocityCS(gatherTargets(record, 0, true));
        six.SetTargetPositionCS(gatherTargets(record, 0, false));
        six.SetTargetAngularVelocityCS(gatherTargets(record, 3, true));
        six.SetTargetOrientationCS(Converter3D::toJolt(record.targetRotation));
        six.SetMotorState(axis, toJolt(record.axes[index].motor.state));
        return;
    }
    default:
        return;
    }
}

// The space of Jolt turns a quarter turn back around `x` from the space of the joint, which takes the normal from its `y` to its `z`.
JPH::Quat Joints3D::toSwingTwistSpace(const math::Quat& value) noexcept {
    const JPH::Quat turn = JPH::Quat::sRotation(JPH::Vec3::sAxisX(), -0.5F * JPH::JPH_PI);
    return (turn.Conjugated() * Converter3D::toJolt(value) * turn).Normalized();
}

JPH::Vec3 Joints3D::toSwingTwistSpace(math::Vec3 value) noexcept {
    return JPH::Quat::sRotation(JPH::Vec3::sAxisX(), 0.5F * JPH::JPH_PI) * Converter3D::toJolt(value);
}

JPH::Vec3 Joints3D::gatherTargets(const Record& record, std::size_t first, bool velocity) noexcept {
    std::array<float, 3> targets{};
    for (std::size_t each = 0; each < targets.size(); ++each) {
        const Joint3D::Motor& motor = record.axes[first + each].motor;
        targets[each] = velocity ? motor.targetVelocity : motor.targetPosition;
    }

    return {targets[0], targets[1], targets[2]};
}

// A fixed axis has a lower limit above its upper one, as Jolt reads it, and a free axis the widest limits.
float Joints3D::limitOf(const Joint3D::AxisSettings& settings, bool lower) noexcept {
    switch (settings.mode) {
    case Joint3D::AxisMode::Fixed:
        return lower ? FLT_MAX : -FLT_MAX;
    case Joint3D::AxisMode::Limited:
        return lower ? settings.lower : settings.upper;
    case Joint3D::AxisMode::Free:
        break;
    }

    return lower ? -FLT_MAX : FLT_MAX;
}

JPH::Vec3 Joints3D::gatherLimits(const Record& record, std::size_t first, bool lower) noexcept {
    return {limitOf(record.axes[first], lower), limitOf(record.axes[first + 1], lower), limitOf(record.axes[first + 2], lower)};
}

math::Quat Joints3D::getTargetRotation(JointId id) const {
    return getRecord(id).targetRotation;
}

void Joints3D::setTargetRotation(JointId id, const math::Quat& value) {
    Record& record = getRecord(id);
    record.targetRotation = value;
    if (record.type == Joint3D::Type::SwingTwist) {
        dynamic_cast<JPH::SwingTwistConstraint&>(*record.constraint).SetTargetOrientationCS(toSwingTwistSpace(value));
    } else {
        dynamic_cast<JPH::SixDOFConstraint&>(*record.constraint).SetTargetOrientationCS(Converter3D::toJolt(value));
    }

    wake(record);
}

math::Vec3 Joints3D::getTargetAngularVelocity(JointId id) const {
    return getRecord(id).targetAngularVelocity;
}

void Joints3D::setTargetAngularVelocity(JointId id, math::Vec3 value) {
    Record& record = getRecord(id);
    record.targetAngularVelocity = value;
    dynamic_cast<JPH::SwingTwistConstraint&>(*record.constraint).SetTargetAngularVelocityCS(toSwingTwistSpace(value));
    wake(record);
}

Joint3D::AxisSettings Joints3D::getAxis(JointId id, Joint3D::Axis axis) const {
    return getRecord(id).axes[static_cast<std::size_t>(axis)];
}

// Jolt holds the limits of the axes that move along and of the axes that turn as three of each, so a change of one axis sets them all again.
void Joints3D::applyAxisLimits(const Record& record) {
    auto& six = dynamic_cast<JPH::SixDOFConstraint&>(*record.constraint);
    six.SetTranslationLimits(gatherLimits(record, 0, true), gatherLimits(record, 0, false));
    six.SetRotationLimits(gatherLimits(record, 3, true), gatherLimits(record, 3, false));
}

void Joints3D::applyAxis(const Record& record, std::size_t index) {
    auto& six = dynamic_cast<JPH::SixDOFConstraint&>(*record.constraint);
    const auto axis = static_cast<JPH::SixDOFConstraintSettings::EAxis>(index);
    if (index < static_cast<std::size_t>(JPH::SixDOFConstraintSettings::EAxis::NumTranslation)) {
        six.SetLimitsSpringSettings(axis, toJolt(record.axes[index].limitSpring));
    }

    six.SetMaxFriction(axis, record.axes[index].friction);
}

void Joints3D::setAxis(JointId id, Joint3D::Axis axis, const Joint3D::AxisSettings& value) {
    Record& record = getRecord(id);
    const auto index = static_cast<std::size_t>(axis);
    record.axes[index] = value;
    applyAxisLimits(record);
    applyAxis(record, index);
    applyMotor(record, static_cast<Joint3D::MotorSlot>(static_cast<std::size_t>(Joint3D::MotorSlot::X) + index));
    wake(record);
}

} // namespace haylen::physics3d::jolt
