#include "3d/physics/JointValidator3D.hpp"

#include <cmath>
#include <format>
#include <stdexcept>

#include "haylen/math/AngleLimit.hpp"

namespace haylen::physics3d {

void JointValidator3D::requireNonNegative(std::string_view what, float value) {
    if (!std::isfinite(value) || value < 0.0F) {
        throw std::invalid_argument(std::format("The {} of a 3D joint must be a finite number of zero or more.", what));
    }
}

void JointValidator3D::requireFinite(std::string_view what, math::Vec3 value) {
    if (!value.isFinite()) {
        throw std::invalid_argument(std::format("The {} of a 3D joint must be a vector of three finite numbers.", what));
    }
}

void JointValidator3D::requireDirection(std::string_view what, math::Vec3 value) {
    requireFinite(what, value);
    if (value.getLength() <= kTolerance) {
        throw std::invalid_argument(std::format("The {} of a 3D joint must point somewhere, so it cannot be zero.", what));
    }
}

void JointValidator3D::requirePerpendicular(math::Vec3 axis, math::Vec3 normal) {
    if (std::abs(math::Vec3::dot(axis.getNormalized(), normal.getNormalized())) > kTolerance) {
        throw std::invalid_argument("The normal of a 3D joint must stand at a right angle to its axis.");
    }
}

void JointValidator3D::requireRotation(std::string_view what, const math::Quat& value) {
    const float length = value.getLength();
    if (!std::isfinite(length) || std::abs(length - 1.0F) > kTolerance) {
        throw std::invalid_argument(std::format("The {} of a 3D joint must be a rotation, a quaternion of length one.", what));
    }
}

void JointValidator3D::requireBreakLimit(std::optional<float> value) {
    if (value && (!std::isfinite(*value) || *value < 0.0F)) {
        throw std::invalid_argument("The break force and the break torque of a 3D joint must be finite numbers of zero or more.");
    }
}

bool JointValidator3D::turnsAroundAxis(Joint3D::Type type) noexcept {
    return type == Joint3D::Type::Hinge || type == Joint3D::Type::SwingTwist;
}

bool JointValidator3D::turnsAroundAxis(Joint3D::Axis axis) noexcept {
    return axis == Joint3D::Axis::RotationX || axis == Joint3D::Axis::RotationY || axis == Joint3D::Axis::RotationZ;
}

void JointValidator3D::requireLimits(Joint3D::Type type, float lower, float upper) {
    if (!std::isfinite(lower) || !std::isfinite(upper) || lower > upper) {
        throw std::invalid_argument("The limits of a 3D joint must be finite numbers, the lower one not above the upper one.");
    }

    if (turnsAroundAxis(type) && (!math::AngleLimit::halfTurn().holdsEitherWay(lower) || !math::AngleLimit::halfTurn().holdsEitherWay(upper))) {
        throw std::invalid_argument("The limits of the angle of a 3D joint lie within half a turn, from -pi to pi radians.");
    }

    if ((type == Joint3D::Type::Distance || type == Joint3D::Type::Pulley) && lower < 0.0F) {
        throw std::invalid_argument("The limits of the length of a 3D joint must be zero or more.");
    }
}

void JointValidator3D::requireSpring(const Joint3D::Spring& value) {
    requireNonNegative("frequency of a spring", value.frequency);
    requireNonNegative("stiffness of a spring", value.stiffness);
    requireNonNegative("damping of a spring", value.damping);
}

void JointValidator3D::requireConeAngle(float value) {
    if (!math::AngleLimit::halfTurn().holds(value)) {
        throw std::invalid_argument("The half angle of the cone of a 3D joint must be from 0 to pi radians.");
    }
}

// The limits of a length and of a way along an axis are no angles, so they stay as they are.
float JointValidator3D::toExactLimit(Joint3D::Type type, float limit) noexcept {
    return turnsAroundAxis(type) ? math::AngleLimit::halfTurn().toExact(limit) : limit;
}

Joint3D::AxisSettings JointValidator3D::toExact(Joint3D::Axis axis, Joint3D::AxisSettings value) {
    if (turnsAroundAxis(axis) && value.mode == Joint3D::AxisMode::Limited) {
        value.lower = math::AngleLimit::halfTurn().toExact(value.lower);
        value.upper = math::AngleLimit::halfTurn().toExact(value.upper);
    }

    return value;
}

Joint3D::Options JointValidator3D::toExact(Joint3D::Type type, Joint3D::Options options) {
    if (options.lower) {
        options.lower = toExactLimit(type, *options.lower);
        options.upper = toExactLimit(type, *options.upper);
    }

    options.halfConeAngle = math::AngleLimit::halfTurn().toExact(options.halfConeAngle);
    options.planeHalfConeAngle = math::AngleLimit::halfTurn().toExact(options.planeHalfConeAngle);
    for (std::size_t axis = 0; axis < options.axes.size(); ++axis) {
        options.axes[axis] = toExact(static_cast<Joint3D::Axis>(axis), options.axes[axis]);
    }

    return options;
}

void JointValidator3D::requireRatio(float value) {
    if (!std::isfinite(value) || value == 0.0F) {
        throw std::invalid_argument("The ratio of a 3D joint must be a finite number that is not zero.");
    }
}

void JointValidator3D::requirePriority(int value) {
    if (value < 0) {
        throw std::invalid_argument("The priority of a 3D joint must be zero or more.");
    }
}

void JointValidator3D::requireMotor(Joint3D::Type type, const Joint3D::Motor& value) {
    if (!std::isfinite(value.targetVelocity) || !std::isfinite(value.targetPosition)) {
        throw std::invalid_argument("The targets of the motor of a 3D joint must be finite numbers.");
    }

    if (std::isnan(value.maxForce) || value.maxForce < 0.0F || std::isnan(value.maxTorque) || value.maxTorque < 0.0F) {
        throw std::invalid_argument("The max force and the max torque of the motor of a 3D joint must be zero or more.");
    }

    if (type == Joint3D::Type::Path && (value.targetPosition < 0.0F || value.targetPosition > 1.0F)) {
        throw std::invalid_argument("The motor of a path joint drives toward a share of its path, so its target position must be from 0 to 1.");
    }

    requireSpring(value.spring);
    const bool drives = value.spring.mode == Joint3D::SpringMode::Frequency ? value.spring.frequency > 0.0F : value.spring.stiffness > 0.0F || value.spring.damping > 0.0F;
    if (value.state == Joint3D::MotorState::Position && !drives) {
        throw std::invalid_argument("The motor of a 3D joint in the state \"position\" drives through its spring, which needs a \"frequency\" above zero, or a \"stiffness\" or a \"damping\" above zero in the modes \"stiffness\" and \"acceleration\".");
    }
}

void JointValidator3D::requireAxis(Joint3D::Axis axis, const Joint3D::AxisSettings& value) {
    const bool turns = turnsAroundAxis(axis);
    if (value.mode == Joint3D::AxisMode::Limited) {
        requireLimits(turns ? Joint3D::Type::Hinge : Joint3D::Type::Slider, value.lower, value.upper);
    }

    requireSpring(value.limitSpring);
    requireNonNegative("friction of an axis", value.friction);
    requireMotor(Joint3D::Type::SixDof, value.motor);
    if (turns) {
        requireTurnMotor(value.motor);
    }
}

// The three turns of a six degrees of freedom joint reach one rotation together, which three angles of their own cannot name, so their motors of position drive toward the target rotation of the joint.
void JointValidator3D::requireTurnMotor(const Joint3D::Motor& value) {
    if (value.targetPosition != 0.0F) {
        throw std::invalid_argument("The motor of a turning axis of a six degrees of freedom 3D joint takes no target position. Set the target rotation of the joint, which its motors of position drive toward.");
    }
}

void JointValidator3D::requireMotorSlot(Joint3D::Type type, Joint3D::MotorSlot slot) {
    const bool main = slot == Joint3D::MotorSlot::Main && (type == Joint3D::Type::Hinge || type == Joint3D::Type::Slider || type == Joint3D::Type::Path || type == Joint3D::Type::SwingTwist);
    const bool swing = slot == Joint3D::MotorSlot::Swing && type == Joint3D::Type::SwingTwist;
    const bool axis = slot != Joint3D::MotorSlot::Main && slot != Joint3D::MotorSlot::Swing && type == Joint3D::Type::SixDof;
    if (!main && !swing && !axis) {
        throw std::logic_error(std::format("A 3D joint of the type \"{}\" has no such motor. Hinges, sliders, paths and swing twist joints have a main motor, swing twist joints a swing motor, and six degrees of freedom joints a motor for each axis.", core::EnumNames<Joint3D::Type>::name(type)));
    }
}

// Every type reads the points, its axes and its own settings, and every other setting keeps its default without effect.
void JointValidator3D::checkOptions(Joint3D::Type type, const Joint3D::Options& options) {
    requireFinite("point", options.point);
    if (options.secondPoint) {
        requireFinite("second point", *options.secondPoint);
    }

    if (type == Joint3D::Type::Hinge || type == Joint3D::Type::Slider || type == Joint3D::Type::Cone || type == Joint3D::Type::SwingTwist || type == Joint3D::Type::SixDof) {
        requireDirection("axis", options.axis);
        requireDirection("normal", options.normal);
        requirePerpendicular(options.axis, options.normal);
    }

    if (options.lower.has_value() != options.upper.has_value()) {
        throw std::invalid_argument("A 3D joint takes both of its limits or neither.");
    }

    if (options.lower) {
        requireLimits(type, *options.lower, *options.upper);
    }

    requireSpring(options.limitSpring);
    requireNonNegative("friction", options.friction);
    requireConeAngle(options.halfConeAngle);
    requireConeAngle(options.planeHalfConeAngle);
    requireMotor(type, options.motor);
    requireMotor(type, options.swingMotor);
    requireRotation("target rotation", options.targetRotation);
    requireFinite("target angular velocity", options.targetAngularVelocity);
    for (std::size_t axis = 0; axis < options.axes.size(); ++axis) {
        requireAxis(static_cast<Joint3D::Axis>(axis), options.axes[axis]);
    }

    if (type == Joint3D::Type::Path) {
        if (!options.path || options.path->getPoints().size() < 2) {
            throw std::invalid_argument("A path joint needs the option \"path\", a spline of two points or more.");
        }

        if (!std::isfinite(options.pathFraction) || options.pathFraction < 0.0F || options.pathFraction > 1.0F) {
            throw std::invalid_argument("The path fraction of a 3D joint must be from 0 to 1.");
        }
    }

    if (type == Joint3D::Type::Gear || type == Joint3D::Type::RackAndPinion) {
        requireDirection("axis", options.axis);
        requireDirection("second axis", options.secondAxis);
    }

    requireRatio(options.ratio);
    requireFinite("fixed point", options.fixedPoint);
    requireFinite("second fixed point", options.secondFixedPoint);
    requirePriority(options.priority);
    if (options.velocitySteps < 0 || options.velocitySteps > kMaxSteps || options.positionSteps < 0 || options.positionSteps > kMaxSteps) {
        throw std::invalid_argument("The velocity steps and the position steps of a 3D joint must be from 0 to 255.");
    }

    requireBreakLimit(options.breakForce);
    requireBreakLimit(options.breakTorque);
}

} // namespace haylen::physics3d
