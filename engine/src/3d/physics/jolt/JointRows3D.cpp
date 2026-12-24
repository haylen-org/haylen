#include "3d/physics/jolt/JointRows3D.hpp"

#include <algorithm>
#include <cmath>
#include <limits>

#include "3d/physics/jolt/Converter3D.hpp"
#include "haylen/math/Math.hpp"

namespace haylen::physics3d::jolt {

JointRows3D::JointRows3D(JointId id, const JPH::TwoBodyConstraint& constraint, const JPH::Body& first, const JPH::Body& second, bool bodyOnSecond, std::optional<BodyId> otherBody, std::vector<JointRow>& target) : joint(id), other(otherBody), rows(target), onSecond(bodyOnSecond) {
    const JPH::Mat44 firstFrame = first.GetCenterOfMassTransform() * constraint.GetConstraintToBody1Matrix();
    const JPH::Mat44 secondFrame = second.GetCenterOfMassTransform() * constraint.GetConstraintToBody2Matrix();
    firstPoint = Converter3D::fromJolt(firstFrame.GetTranslation());
    secondPoint = Converter3D::fromJolt(secondFrame.GetTranslation());
    secondCenter = Converter3D::fromJolt(second.GetCenterOfMassPosition());
    firstRotation = Converter3D::fromJolt(firstFrame.GetQuaternion());
    secondRotation = Converter3D::fromJolt(secondFrame.GetQuaternion());
}

math::Vec3 JointRows3D::getAxis(int index) const {
    return firstRotation.rotate(kAxes[static_cast<std::size_t>(index)]);
}

math::Vec3 JointRows3D::getSecondAxis(int index) const {
    return secondRotation.rotate(kAxes[static_cast<std::size_t>(index)]);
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
    addSame(false, axis, -getMove(axis), 0.0F, -infinite, infinite);
}

// The turn goes the short way round, so a frame that stands half a turn and a little away turns back by the little.
math::Vec3 JointRows3D::getTurn(const math::Quat& relative) const {
    const math::Quat held = firstRotation * relative;
    math::Quat turn = secondRotation * held.getInverse();
    if (turn.w < 0.0F) {
        turn = {-turn.x, -turn.y, -turn.z, -turn.w};
    }

    if (math::Vec3{turn.x, turn.y, turn.z}.isZero()) {
        return {};
    }

    return turn.getAxis() * turn.getAngle();
}

void JointRows3D::lockTurn() {
    lockTurnAt(math::Quat::identity());
}

void JointRows3D::lockTurnAround(math::Vec3 axis) {
    const float infinite = std::numeric_limits<float>::infinity();
    addSame(true, axis, -math::Vec3::dot(getTurn(math::Quat::identity()), axis), 0.0F, -infinite, infinite);
}

void JointRows3D::lockTurnAt(const math::Quat& relative) {
    const math::Vec3 turn = getTurn(relative);
    const float infinite = std::numeric_limits<float>::infinity();
    for (const math::Vec3 axis : kAxes) {
        addSame(true, axis, -math::Vec3::dot(turn, axis), 0.0F, -infinite, infinite);
    }
}

// The axis of the second body turns onto that of the first around their cross product.
void JointRows3D::lockAxes(math::Vec3 firstAxis, math::Vec3 secondAxis, math::Vec3 across, math::Vec3 otherAcross) {
    const math::Vec3 turn = math::Vec3::cross(secondAxis, firstAxis);
    const float infinite = std::numeric_limits<float>::infinity();
    for (const math::Vec3 axis : {across, otherAcross}) {
        addSame(true, axis, math::Vec3::dot(turn, axis), 0.0F, -infinite, infinite);
    }
}

void JointRows3D::lockHinge() {
    lockAxes(getAxis(0), getSecondAxis(0), getAxis(1), getAxis(2));
}

void JointRows3D::limitBetween(bool turn, math::Vec3 axis, float value, float lower, float upper, const std::optional<Joint3D::Spring>& spring) {
    const float infinite = std::numeric_limits<float>::infinity();
    if (!spring) {
        addSame(turn, axis, lower - value, 0.0F, 0.0F, infinite);
        addSame(turn, -axis, value - upper, 0.0F, 0.0F, infinite);
        return;
    }

    if (value <= lower) {
        addSame(turn, axis, lower - value, 0.0F, 0.0F, infinite, spring);
    } else if (value >= upper) {
        addSame(turn, -axis, value - upper, 0.0F, 0.0F, infinite, spring);
    }
}

void JointRows3D::limitMove(math::Vec3 axis, float value, float lower, float upper, const std::optional<Joint3D::Spring>& spring) {
    limitBetween(false, axis, value, lower, upper, spring);
}

void JointRows3D::limitTurn(math::Vec3 axis, float value, float lower, float upper, const std::optional<Joint3D::Spring>& spring) {
    limitBetween(true, axis, value, lower, upper, spring);
}

// Points that stand on each other give the length no direction, so a joint that holds them together locks the point instead, and a spring of one length pulls both ways.
void JointRows3D::limitLength(float lower, float upper, const std::optional<Joint3D::Spring>& spring) {
    static constexpr float kShortest = 1e-5F;
    const float length = getLength();
    if (length < kShortest) {
        if (upper < kShortest) {
            lockPoint();
        }

        return;
    }

    const math::Vec3 axis = (secondPoint - firstPoint) / length;
    if (spring && lower == upper) {
        const float infinite = std::numeric_limits<float>::infinity();
        addSame(false, axis, lower - length, 0.0F, -infinite, infinite, spring);
        return;
    }

    limitMove(axis, length, lower, upper, spring);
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

    addSame(true, -axis, angle - largest, 0.0F, 0.0F, std::numeric_limits<float>::infinity());
}

void JointRows3D::limitCone(float halfAngle) {
    const math::Vec3 firstAxis = getAxis(0);
    const math::Vec3 secondAxis = getSecondAxis(0);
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

void JointRows3D::addSame(bool turn, math::Vec3 direction, float depth, float velocity, float lower, float upper, const std::optional<Joint3D::Spring>& spring) {
    add(getFirstPart(turn, direction), getSecondPart(turn, direction), depth, velocity, lower, upper, spring);
}

// The body on the first side moves the opposite way of its part, so its row measures the same motion of the second side against the first as the row of the body on the second side.
void JointRows3D::add(const Part& first, const Part& second, float depth, float velocity, float lower, float upper, const std::optional<Joint3D::Spring>& spring) {
    const Part& body = onSecond ? second : first;
    const Part& away = onSecond ? first : second;
    const float sign = onSecond ? 1.0F : -1.0F;
    rows.push_back({.joint = joint, .other = other, .turn = body.turn, .otherTurn = away.turn, .point = body.point, .otherPoint = away.point, .direction = body.direction * sign, .otherDirection = away.direction * sign, .depth = depth, .velocity = velocity, .lower = lower, .upper = upper, .spring = spring});
}

} // namespace haylen::physics3d::jolt
