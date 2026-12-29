#include "2d/physics/JointValidator2D.hpp"

#include <cmath>
#include <stdexcept>

#include "haylen/math/Math.hpp"

namespace haylen::physics2d {

const float JointValidator2D::kHingeLimit = 0.99F * math::Math::kPi;

Joint2D::Options JointValidator2D::check(Joint2D::Type type, const Joint2D::Options& options, bool toWorld, float pixelsPerMeter) {
    if (toWorld && type == Joint2D::Type::Filter) {
        throw std::invalid_argument("A filter joint needs a second body.");
    }

    const math::Vec2 secondPoint = options.secondPoint.value_or(options.point);
    if (!options.point.isFinite() || !secondPoint.isFinite() || !options.axis.isFinite()) {
        throw std::invalid_argument("A joint needs finite points and a finite axis.");
    }

    if ((type == Joint2D::Type::Slider || type == Joint2D::Type::Wheel) && options.axis.isZero()) {
        throw std::invalid_argument("A slider or a wheel needs an axis that is not zero.");
    }

    if (options.lower.has_value() != options.upper.has_value()) {
        throw std::invalid_argument("A 2D joint takes both of its limits or neither.");
    }

    if (options.lower) {
        checkLimits(type, *options.lower, *options.upper);
    }

    checkMotor(type, options.motor);
    checkSpring(options.spring);
    checkFriction(options.friction);
    if (options.friction > 0.0F && type != Joint2D::Type::Hinge && type != Joint2D::Type::Slider) {
        throw std::invalid_argument("Only hinges and sliders have a friction.");
    }

    checkBreakLimit(options.breakForce);
    checkBreakLimit(options.breakTorque);

    Joint2D::Options checked = options;
    if (type == Joint2D::Type::Distance) {
        checked.restLength = options.restLength == 0.0F ? math::Vec2::distance(options.point, secondPoint) : options.restLength;
        checkRestLength(checked.restLength, pixelsPerMeter);
    }

    return checked;
}

void JointValidator2D::checkLimits(Joint2D::Type type, float lower, float upper) {
    if (type != Joint2D::Type::Hinge && type != Joint2D::Type::Slider && type != Joint2D::Type::Wheel && type != Joint2D::Type::Distance) {
        throw std::invalid_argument("Only hinges, sliders, wheels and distance joints take limits.");
    }

    if (type == Joint2D::Type::Hinge && !(lower <= upper && lower >= -kHingeLimit && upper <= kHingeLimit)) {
        throw std::invalid_argument("A hinge needs a lower limit that is not above the upper one, both within 0.99 pi radians of zero.");
    }

    if (!(lower <= upper) || !std::isfinite(lower) || !std::isfinite(upper)) {
        throw std::invalid_argument("A joint needs finite limits whose lower one is not above the upper one.");
    }
}

void JointValidator2D::checkMotor(Joint2D::Type type, const Joint2D::Motor& value) {
    const bool finite = std::isfinite(value.targetVelocity) && std::isfinite(value.targetPosition) && std::isfinite(value.maxForce) && std::isfinite(value.maxTorque);
    if (!finite || value.maxForce < 0.0F || value.maxTorque < 0.0F) {
        throw std::invalid_argument("A joint motor needs a finite target velocity and target position, and a finite most force and torque of zero or more.");
    }

    checkSpring(value.spring);
    if (value.state == Joint2D::MotorState::Position && type != Joint2D::Type::Hinge && type != Joint2D::Type::Slider) {
        throw std::invalid_argument("Only hinges and sliders drive toward a position.");
    }

    if (value.state == Joint2D::MotorState::Position && value.targetVelocity != 0.0F) {
        throw std::invalid_argument("A joint motor in the state \"position\" drives toward its \"targetPosition\" alone and takes no \"targetVelocity\". Leave \"targetVelocity\" at 0, or drive in the state \"velocity\".");
    }

    if (value.state == Joint2D::MotorState::Position && value.spring.frequency == 0.0F) {
        throw std::invalid_argument("A joint motor in the state \"position\" drives through its spring, which needs a \"frequency\" above zero.");
    }

    const bool drives = type == Joint2D::Type::Hinge || type == Joint2D::Type::Slider || type == Joint2D::Type::Wheel || type == Joint2D::Type::Distance;
    if (value.state == Joint2D::MotorState::Velocity && !drives) {
        throw std::invalid_argument("Only hinges, sliders, wheels and distance joints drive at a velocity.");
    }
}

void JointValidator2D::checkSpring(const Joint2D::Spring& value) {
    if (!std::isfinite(value.frequency) || !std::isfinite(value.damping) || value.frequency < 0.0F || value.damping < 0.0F) {
        throw std::invalid_argument("A joint spring needs a finite frequency and damping ratio of zero or more.");
    }
}

void JointValidator2D::checkFriction(float value) {
    if (!std::isfinite(value) || value < 0.0F) {
        throw std::invalid_argument("The friction of a 2D joint must be a finite number of zero or more.");
    }
}

void JointValidator2D::checkConstraintSpring(const Joint2D::Spring& value) {
    if (!std::isfinite(value.frequency) || !std::isfinite(value.damping) || value.frequency <= 0.0F || value.damping < 0.0F) {
        throw std::invalid_argument("A joint needs a constraint spring of a positive frequency and a finite damping ratio of zero or more.");
    }
}

void JointValidator2D::checkRestLength(float value, float pixelsPerMeter) {
    if (!(value / pixelsPerMeter >= kMinRestLength) || !std::isfinite(value)) {
        throw std::invalid_argument("A distance joint needs a rest length of at least 0.005 meters.");
    }
}

void JointValidator2D::checkBreakLimit(std::optional<float> value) {
    if (value && !(*value >= 0.0F)) {
        throw std::invalid_argument("A joint needs a break force and a break torque of zero or more.");
    }
}

} // namespace haylen::physics2d
