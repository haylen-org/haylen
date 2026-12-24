#include "3d/physics/jolt/MotorAim3D.hpp"

#include <algorithm>
#include <cmath>

#include "haylen/math/Math.hpp"

namespace haylen::physics3d::jolt {

std::optional<float> MotorAim3D::boundSpeed(float speed, float position, const Limits& limits, float seconds) noexcept {
    if (limits.soft) {
        const bool held = (position > limits.upper + kPastLimit && speed >= 0.0F) || (position < limits.lower - kPastLimit && speed <= 0.0F);
        if (held) {
            return std::nullopt;
        }
    }

    const float forward = std::max(limits.upper - position, 0.0F) / seconds;
    const float backward = std::max(position - limits.lower, 0.0F) / seconds;
    return std::clamp(speed, -backward, forward);
}

float MotorAim3D::boundTarget(float target, const Limits& limits) noexcept {
    return std::clamp(target, limits.lower, limits.upper);
}

float MotorAim3D::boundAngle(float target, float angle, const Limits& limits) noexcept {
    const float within = boundTarget(target, limits);
    const float most = math::Math::kPi - kUnderHalfTurn;
    return std::abs(within - angle) > math::Math::kPi ? angle + std::copysign(most, within - angle) : within;
}

math::Quat MotorAim3D::boundTwist(const math::Quat& target, const math::Quat& relative, const Limits& twist) noexcept {
    if (twist.upper - twist.lower >= math::Math::kTau) {
        return target;
    }

    const math::Vec3 axis = math::Vec3::right();
    const float wanted = boundTarget(target.getTwistAngle(axis), twist);
    const float angle = boundAngle(wanted, relative.getTwistAngle(axis), twist);
    return angle == wanted ? target : target.getSwingTwist(axis).swing * math::Quat::fromAxisAngle(axis, angle);
}

// The solver bounds the swing by the vector part of its rotation, whose rate is half the spin times the scalar part, so the way that the step makes measures there. A half angle of 0 holds its axis, which no motor turns.
math::Vec3 MotorAim3D::boundSwing(math::Vec3 spin, const math::Quat& relative, float yHalfAngle, float zHalfAngle, float seconds) noexcept {
    static constexpr float kSmallestRate = 1.0e-4F;
    const math::Quat::SwingTwist parts = relative.getSwingTwist(math::Vec3::right());
    const float side = parts.swing.w < 0.0F ? -1.0F : 1.0F;
    const float rate = 0.5F * std::abs(parts.swing.w) * seconds;
    if (rate < kSmallestRate * seconds) {
        return spin;
    }

    const float ySine = math::Math::sin(0.5F * yHalfAngle);
    const float zSine = math::Math::sin(0.5F * zHalfAngle);
    const bool turnsY = ySine > kNarrowest;
    const bool turnsZ = zSine > kNarrowest;
    const math::Vec3 turned = parts.twist.rotate({0.0F, spin.y, spin.z});
    const float y = parts.swing.y * side;
    const float z = parts.swing.z * side;
    float yGoal = turnsY ? y + turned.y * rate : y;
    float zGoal = turnsZ ? z + turned.z * rate : z;
    const float reach = measureReach(yGoal, zGoal, ySine, zSine);
    const float most = std::max(measureReach(y, z, ySine, zSine), 1.0F);
    if (reach <= most && turnsY && turnsZ) {
        return spin;
    }

    if (reach > most) {
        yGoal = turnsY ? yGoal * most / reach : y;
        zGoal = turnsZ ? zGoal * most / reach : z;
    }

    const math::Vec3 bounded = parts.twist.getInverse().rotate({0.0F, (yGoal - y) / rate, (zGoal - z) / rate});
    return {spin.x, bounded.y, bounded.z};
}

float MotorAim3D::measureReach(float y, float z, float ySine, float zSine) noexcept {
    const float along = ySine > kNarrowest ? y / ySine : 0.0F;
    const float across = zSine > kNarrowest ? z / zSine : 0.0F;
    return std::sqrt(along * along + across * across);
}

} // namespace haylen::physics3d::jolt
