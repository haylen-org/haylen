#include "3d/physics/jolt/JointRows3D.hpp"

#include <algorithm>
#include <cmath>
#include <limits>

#include "3d/physics/jolt/Converter.hpp"
#include "haylen/math/Math.hpp"

namespace haylen::physics3d::jolt {

JointRows3D::JointRows3D(const JPH::TwoBodyConstraint& constraint, const JPH::Body& first, const JPH::Body& second, bool onSecond, std::optional<BodyId> otherBody, std::vector<JointRow>& target) : other(otherBody), rows(target), side(onSecond ? 1.0F : -1.0F) {
    const JPH::Mat44 firstFrame = first.GetCenterOfMassTransform() * constraint.GetConstraintToBody1Matrix();
    const JPH::Mat44 secondFrame = second.GetCenterOfMassTransform() * constraint.GetConstraintToBody2Matrix();
    firstPoint = Converter::fromJolt(firstFrame.GetTranslation());
    secondPoint = Converter::fromJolt(secondFrame.GetTranslation());
    firstRotation = Converter::fromJolt(firstFrame.GetQuaternion());
    secondRotation = Converter::fromJolt(secondFrame.GetQuaternion());
}

math::Vec3 JointRows3D::getAxis(int index) const {
    return firstRotation.rotate(kAxes[static_cast<std::size_t>(index)]);
}

float JointRows3D::getMove(math::Vec3 axis) const {
    return math::Vec3::dot(secondPoint - firstPoint, axis);
}

float JointRows3D::getLength() const {
    return (secondPoint - firstPoint).getLength();
}

math::Quat JointRows3D::getRelative() const {
    const math::Quat relative = firstRotation.getInverse() * secondRotation;
    return relative.w < 0.0F ? math::Quat{-relative.x, -relative.y, -relative.z, -relative.w} : relative;
}

float JointRows3D::getTwist() const {
    const math::Quat relative = getRelative();
    return 2.0F * math::Math::atan2(relative.x, relative.w);
}

void JointRows3D::lockPoint() {
    for (const math::Vec3 axis : kAxes) {
        lockMove(axis);
    }
}

void JointRows3D::lockMove(math::Vec3 axis) {
    const float infinite = std::numeric_limits<float>::infinity();
    add(false, axis, -side * getMove(axis), 0.0F, -infinite, infinite);
}

// The turn of the body against the other one is a vector along its axis as long as its angle, which the body turns back by.
math::Vec3 JointRows3D::getTurn() const {
    const math::Quat body = side > 0.0F ? secondRotation : firstRotation;
    const math::Quat away = side > 0.0F ? firstRotation : secondRotation;
    const math::Quat turn = body * away.getInverse();
    if (math::Vec3{turn.x, turn.y, turn.z}.isZero()) {
        return {};
    }

    return turn.getAxis() * turn.getAngle();
}

void JointRows3D::lockTurn() {
    for (const math::Vec3 axis : kAxes) {
        lockTurnAround(axis);
    }
}

void JointRows3D::lockTurnAround(math::Vec3 axis) {
    const float infinite = std::numeric_limits<float>::infinity();
    add(true, axis, -math::Vec3::dot(getTurn(), axis), 0.0F, -infinite, infinite);
}

// The axis of the hinge of the body turns onto that of the other body around their cross product, and the rows hold the two axes across the hinge of the other body.
void JointRows3D::lockHinge() {
    const math::Quat body = side > 0.0F ? secondRotation : firstRotation;
    const math::Quat away = side > 0.0F ? firstRotation : secondRotation;
    const math::Vec3 bodyAxis = body.rotate({1.0F, 0.0F, 0.0F});
    const math::Vec3 awayAxis = away.rotate({1.0F, 0.0F, 0.0F});
    const math::Vec3 turn = math::Vec3::cross(bodyAxis, awayAxis);
    const float infinite = std::numeric_limits<float>::infinity();
    for (const math::Vec3 across : {away.rotate({0.0F, 1.0F, 0.0F}), away.rotate({0.0F, 0.0F, 1.0F})}) {
        add(true, across, math::Vec3::dot(turn, across), 0.0F, -infinite, infinite);
    }
}

void JointRows3D::limitMove(math::Vec3 axis, float value, float lower, float upper) {
    const float infinite = std::numeric_limits<float>::infinity();
    add(false, axis * side, lower - value, 0.0F, 0.0F, infinite);
    add(false, axis * -side, value - upper, 0.0F, 0.0F, infinite);
}

void JointRows3D::limitTurn(math::Vec3 axis, float value, float lower, float upper) {
    const float infinite = std::numeric_limits<float>::infinity();
    add(true, axis * side, lower - value, 0.0F, 0.0F, infinite);
    add(true, axis * -side, value - upper, 0.0F, 0.0F, infinite);
}

// Points that stand on each other give the length no direction, so a joint that holds them together locks the point instead.
void JointRows3D::limitLength(float lower, float upper) {
    static constexpr float kShortest = 1e-5F;
    const float length = getLength();
    if (length < kShortest) {
        if (upper < kShortest) {
            lockPoint();
        }

        return;
    }

    limitMove((secondPoint - firstPoint) / length, length, lower, upper);
}

// A swing that stands straight has no axis to turn back around, which only matters to a joint that never lets it swing.
void JointRows3D::limitBend(math::Vec3 axis, float angle, float largest) {
    static constexpr float kStraight = 1e-6F;
    if (angle < kStraight) {
        if (largest < kStraight) {
            lockHinge();
        }

        return;
    }

    add(true, axis * -side, angle - largest, 0.0F, 0.0F, std::numeric_limits<float>::infinity());
}

void JointRows3D::limitCone(float halfAngle) {
    const math::Vec3 firstAxis = firstRotation.rotate({1.0F, 0.0F, 0.0F});
    const math::Vec3 secondAxis = secondRotation.rotate({1.0F, 0.0F, 0.0F});
    const math::Vec3 across = math::Vec3::cross(firstAxis, secondAxis);
    const float sine = across.getLength();
    const float angle = math::Math::atan2(sine, math::Vec3::dot(firstAxis, secondAxis));
    limitBend(sine > 0.0F ? across / sine : math::Vec3{}, angle, halfAngle);
}

// The turn splits into the swing that follows the twist, whose components along `y` and `z` lie within the ellipse of the sines of the half angles, as the world bounds it, along the direction of the swing.
void JointRows3D::limitSwing(float yHalfAngle, float zHalfAngle) {
    static constexpr float kNarrowest = 1e-12F;
    const math::Quat relative = getRelative();
    const float twistLength = std::sqrt(relative.x * relative.x + relative.w * relative.w);
    const math::Quat twist = twistLength > 0.0F ? math::Quat{relative.x / twistLength, 0.0F, 0.0F, relative.w / twistLength} : math::Quat::identity();
    const math::Quat swing = relative * twist.getInverse();
    const math::Vec3 bend = swing.w < 0.0F ? math::Vec3{0.0F, -swing.y, -swing.z} : math::Vec3{0.0F, swing.y, swing.z};
    const float sine = std::min(bend.getLength(), 1.0F);
    if (sine <= 0.0F) {
        limitBend({}, 0.0F, std::min(yHalfAngle, zHalfAngle));
        return;
    }

    const math::Vec3 direction = bend / bend.getLength();
    const float ySine = math::Math::sin(0.5F * yHalfAngle);
    const float zSine = math::Math::sin(0.5F * zHalfAngle);
    const float reach = direction.y * direction.y / std::max(ySine * ySine, kNarrowest) + direction.z * direction.z / std::max(zSine * zSine, kNarrowest);
    const float largestSine = std::min(1.0F / std::sqrt(reach), 1.0F);
    limitBend(firstRotation.rotate(direction), 2.0F * math::Math::asin(sine), 2.0F * math::Math::asin(largestSine));
}

void JointRows3D::driveMove(math::Vec3 axis, float velocity, float force) {
    add(false, axis * side, 0.0F, velocity, -force, force);
}

void JointRows3D::driveTurn(math::Vec3 axis, float velocity, float torque) {
    add(true, axis * side, 0.0F, velocity, -torque, torque);
}

void JointRows3D::add(bool turn, math::Vec3 direction, float depth, float velocity, float lower, float upper) {
    const bool onSecond = side > 0.0F;
    rows.push_back({.other = other, .turn = turn, .point = onSecond ? secondPoint : firstPoint, .otherPoint = onSecond ? firstPoint : secondPoint, .direction = direction, .depth = depth, .velocity = velocity, .lower = lower, .upper = upper});
}

} // namespace haylen::physics3d::jolt
