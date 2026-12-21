#include "haylen/2d/physics/Joint2D.hpp"

#include <algorithm>
#include <cmath>
#include <limits>
#include <stdexcept>

#include "2d/physics/ValueValidator2D.hpp"
#include "2d/physics/WorldSlots2D.hpp"
#include "haylen/2d/physics/Body2D.hpp"
#include "haylen/2d/physics/World2D.hpp"

namespace haylen::physics2d {

Joint2D::Joint2D(World2D* owner, std::uint64_t handle) noexcept : world(owner), worldKey(owner != nullptr ? owner->key : 0), id(handle) {}

World2D& Joint2D::checkedWorld() const {
    if (world != nullptr && !WorldSlots2D::isLive(worldKey)) {
        throw std::logic_error("The physics world of the joint was destroyed.");
    }

    if (!isValid()) {
        throw std::logic_error("The physics joint was destroyed.");
    }

    return *world;
}

World2D& Joint2D::checkedWorld(std::initializer_list<Type> types, const char* message) const {
    World2D& owner = checkedWorld();
    if (std::ranges::find(types, getType()) == types.end()) {
        throw std::logic_error(message);
    }

    return owner;
}

bool Joint2D::isValid() const noexcept {
    return world != nullptr && WorldSlots2D::isLive(worldKey) && world->simulation->isJointValid(id);
}

void Joint2D::destroy() {
    if (isValid()) {
        world->changeSimulation().destroyJoint(id);
    }
}

Joint2D::Type Joint2D::getType() const {
    return checkedWorld().getSimulation().getJointType(id);
}

Body2D Joint2D::getBodyA() const {
    World2D& owner = checkedWorld();
    return {&owner, owner.getSimulation().getJointBodies(id).first};
}

Body2D Joint2D::getBodyB() const {
    World2D& owner = checkedWorld();
    return {&owner, owner.getSimulation().getJointBodies(id).second};
}

math::Vec2 Joint2D::getAnchorA() const {
    return checkedWorld().getSimulation().getJointVector(id, Simulation2D::JointVector::AnchorA);
}

math::Vec2 Joint2D::getAnchorB() const {
    return checkedWorld().getSimulation().getJointVector(id, Simulation2D::JointVector::AnchorB);
}

math::Vec2 Joint2D::getConstraintForce() const {
    return checkedWorld().getSimulation().getJointVector(id, Simulation2D::JointVector::ConstraintForce);
}

float Joint2D::getConstraintTorque() const {
    return checkedWorld().getSimulation().getJointValue(id, Simulation2D::JointValue::ConstraintTorque);
}

float Joint2D::getLinearSeparation() const {
    return checkedWorld().getSimulation().getJointValue(id, Simulation2D::JointValue::LinearSeparation);
}

float Joint2D::getAngularSeparation() const {
    return checkedWorld().getSimulation().getJointValue(id, Simulation2D::JointValue::AngularSeparation);
}

float Joint2D::getConstraintHertz() const {
    return checkedWorld().getSimulation().getJointValue(id, Simulation2D::JointValue::ConstraintHertz);
}

void Joint2D::setConstraintHertz(float value) {
    Simulation2D& simulation = checkedWorld().changeSimulation();
    simulation.setJointValue(id, Simulation2D::JointValue::ConstraintHertz, ValueValidator2D::checkPositive(value, "A joint needs a positive constraint stiffness."));
}

float Joint2D::getConstraintDampingRatio() const {
    return checkedWorld().getSimulation().getJointValue(id, Simulation2D::JointValue::ConstraintDampingRatio);
}

void Joint2D::setConstraintDampingRatio(float value) {
    Simulation2D& simulation = checkedWorld().changeSimulation();
    simulation.setJointValue(id, Simulation2D::JointValue::ConstraintDampingRatio, ValueValidator2D::checkNotNegative(value, "A joint needs a finite constraint damping ratio of zero or more."));
}

// A joint without a break limit holds an infinite one in the simulation.
std::optional<float> Joint2D::getBreakForce() const {
    const float limit = checkedWorld().getSimulation().getJointValue(id, Simulation2D::JointValue::BreakForce);
    return std::isinf(limit) ? std::nullopt : std::optional(limit);
}

void Joint2D::setBreakForce(std::optional<float> value) {
    Simulation2D& simulation = checkedWorld().changeSimulation();
    if (value && !(*value >= 0.0F)) {
        throw std::invalid_argument("A joint needs a break force and a break torque of zero or more.");
    }

    simulation.setJointValue(id, Simulation2D::JointValue::BreakForce, value.value_or(std::numeric_limits<float>::infinity()));
}

std::optional<float> Joint2D::getBreakTorque() const {
    const float limit = checkedWorld().getSimulation().getJointValue(id, Simulation2D::JointValue::BreakTorque);
    return std::isinf(limit) ? std::nullopt : std::optional(limit);
}

void Joint2D::setBreakTorque(std::optional<float> value) {
    Simulation2D& simulation = checkedWorld().changeSimulation();
    if (value && !(*value >= 0.0F)) {
        throw std::invalid_argument("A joint needs a break force and a break torque of zero or more.");
    }

    simulation.setJointValue(id, Simulation2D::JointValue::BreakTorque, value.value_or(std::numeric_limits<float>::infinity()));
}

math::Vec2 Joint2D::getTarget() const {
    return checkedWorld({Type::Mouse}, "Only mouse joints have a target.").getSimulation().getJointVector(id, Simulation2D::JointVector::Target);
}

void Joint2D::setTarget(math::Vec2 value) {
    checkedWorld({Type::Mouse}, "Only mouse joints have a target.").changeSimulation().setJointVector(id, Simulation2D::JointVector::Target, value);
}

float Joint2D::getAngle() const {
    return checkedWorld({Type::Revolute}, "Only revolute joints have an angle.").getSimulation().getJointValue(id, Simulation2D::JointValue::Angle);
}

float Joint2D::getTranslation() const {
    return checkedWorld({Type::Prismatic}, "Only prismatic joints have a translation.").getSimulation().getJointValue(id, Simulation2D::JointValue::Translation);
}

float Joint2D::getCurrentLength() const {
    return checkedWorld({Type::Distance}, "Only distance joints have a current length.").getSimulation().getJointValue(id, Simulation2D::JointValue::CurrentLength);
}

bool Joint2D::isLimitEnabled() const {
    const World2D& owner = checkedWorld({Type::Revolute, Type::Prismatic, Type::Wheel, Type::Distance}, "Only revolute, prismatic, wheel and distance joints have limits.");
    return owner.getSimulation().getJointFlag(id, Simulation2D::JointFlag::Limit);
}

void Joint2D::setLimitEnabled(bool value) {
    World2D& owner = checkedWorld({Type::Revolute, Type::Prismatic, Type::Wheel, Type::Distance}, "Only revolute, prismatic, wheel and distance joints have limits.");
    owner.changeSimulation().setJointFlag(id, Simulation2D::JointFlag::Limit, value);
}

float Joint2D::getLower() const {
    const World2D& owner = checkedWorld({Type::Revolute, Type::Prismatic, Type::Wheel, Type::Distance}, "Only revolute, prismatic, wheel and distance joints have limits.");
    return owner.getSimulation().getJointValue(id, Simulation2D::JointValue::Lower);
}

float Joint2D::getUpper() const {
    const World2D& owner = checkedWorld({Type::Revolute, Type::Prismatic, Type::Wheel, Type::Distance}, "Only revolute, prismatic, wheel and distance joints have limits.");
    return owner.getSimulation().getJointValue(id, Simulation2D::JointValue::Upper);
}

void Joint2D::setLimits(float lower, float upper) {
    World2D& owner = checkedWorld({Type::Revolute, Type::Prismatic, Type::Wheel, Type::Distance}, "Only revolute, prismatic, wheel and distance joints have limits.");
    if (!(lower <= upper)) {
        throw std::invalid_argument("A joint needs a lower limit that is not above the upper one.");
    }

    if (getType() == Type::Revolute && (lower < -World2D::kRevoluteLimit || upper > World2D::kRevoluteLimit)) {
        throw std::invalid_argument("A revolute joint needs a lower limit that is not above the upper one, both within 0.99 pi radians of zero.");
    }

    owner.changeSimulation().setJointLimits(id, lower, upper);
}

bool Joint2D::isMotorEnabled() const {
    const World2D& owner = checkedWorld({Type::Revolute, Type::Prismatic, Type::Wheel, Type::Distance}, "Only revolute, prismatic, wheel and distance joints have a motor.");
    return owner.getSimulation().getJointFlag(id, Simulation2D::JointFlag::Motor);
}

void Joint2D::setMotorEnabled(bool value) {
    World2D& owner = checkedWorld({Type::Revolute, Type::Prismatic, Type::Wheel, Type::Distance}, "Only revolute, prismatic, wheel and distance joints have a motor.");
    owner.changeSimulation().setJointFlag(id, Simulation2D::JointFlag::Motor, value);
}

float Joint2D::getMotorSpeed() const {
    const World2D& owner = checkedWorld({Type::Revolute, Type::Prismatic, Type::Wheel, Type::Distance}, "Only revolute, prismatic, wheel and distance joints have a motor speed.");
    return owner.getSimulation().getJointValue(id, Simulation2D::JointValue::MotorSpeed);
}

void Joint2D::setMotorSpeed(float value) {
    World2D& owner = checkedWorld({Type::Revolute, Type::Prismatic, Type::Wheel, Type::Distance}, "Only revolute, prismatic, wheel and distance joints have a motor speed.");
    owner.changeSimulation().setJointValue(id, Simulation2D::JointValue::MotorSpeed, value);
}

float Joint2D::getMaxMotorForce() const {
    const World2D& owner = checkedWorld({Type::Prismatic, Type::Distance, Type::Mouse, Type::Motor}, "Only prismatic, distance, mouse and motor joints have a maximum motor force.");
    return owner.getSimulation().getJointValue(id, Simulation2D::JointValue::MaxMotorForce);
}

void Joint2D::setMaxMotorForce(float value) {
    World2D& owner = checkedWorld({Type::Prismatic, Type::Distance, Type::Mouse, Type::Motor}, "Only prismatic, distance, mouse and motor joints have a maximum motor force.");
    const float force = ValueValidator2D::checkNotNegative(value, "A joint needs a finite maximum motor force of zero or more.");
    owner.changeSimulation().setJointValue(id, Simulation2D::JointValue::MaxMotorForce, force);
}

float Joint2D::getMaxMotorTorque() const {
    const World2D& owner = checkedWorld({Type::Revolute, Type::Wheel, Type::Motor}, "Only revolute, wheel and motor joints have a maximum motor torque.");
    return owner.getSimulation().getJointValue(id, Simulation2D::JointValue::MaxMotorTorque);
}

void Joint2D::setMaxMotorTorque(float value) {
    World2D& owner = checkedWorld({Type::Revolute, Type::Wheel, Type::Motor}, "Only revolute, wheel and motor joints have a maximum motor torque.");
    const float torque = ValueValidator2D::checkNotNegative(value, "A joint needs a finite maximum motor torque of zero or more.");
    owner.changeSimulation().setJointValue(id, Simulation2D::JointValue::MaxMotorTorque, torque);
}

float Joint2D::getMotorForce() const {
    const World2D& owner = checkedWorld({Type::Prismatic, Type::Distance}, "Only prismatic and distance joints report a motor force.");
    return owner.getSimulation().getJointValue(id, Simulation2D::JointValue::MotorForce);
}

float Joint2D::getMotorTorque() const {
    const World2D& owner = checkedWorld({Type::Revolute, Type::Wheel}, "Only revolute and wheel joints report a motor torque.");
    return owner.getSimulation().getJointValue(id, Simulation2D::JointValue::MotorTorque);
}

bool Joint2D::isSpringEnabled() const {
    const World2D& owner = checkedWorld({Type::Distance, Type::Revolute, Type::Prismatic, Type::Wheel, Type::Mouse, Type::Motor, Type::Weld}, "Only distance, revolute, prismatic, wheel, mouse, motor and weld joints have a spring.");
    return owner.getSimulation().getJointFlag(id, Simulation2D::JointFlag::Spring);
}

void Joint2D::setSpringEnabled(bool value) {
    World2D& owner = checkedWorld({Type::Distance, Type::Revolute, Type::Prismatic, Type::Wheel}, "Only distance, revolute, prismatic and wheel joints switch their spring.");
    owner.changeSimulation().setJointFlag(id, Simulation2D::JointFlag::Spring, value);
}

float Joint2D::getHertz() const {
    const World2D& owner = checkedWorld({Type::Distance, Type::Revolute, Type::Prismatic, Type::Wheel, Type::Mouse, Type::Motor, Type::Weld}, "Only distance, revolute, prismatic, wheel, mouse, motor and weld joints have a spring.");
    return owner.getSimulation().getJointValue(id, Simulation2D::JointValue::Hertz);
}

void Joint2D::setHertz(float value) {
    World2D& owner = checkedWorld({Type::Distance, Type::Revolute, Type::Prismatic, Type::Wheel, Type::Mouse, Type::Motor, Type::Weld}, "Only distance, revolute, prismatic, wheel, mouse, motor and weld joints have a spring.");
    const float hertz = ValueValidator2D::checkNotNegative(value, "A joint spring needs a finite stiffness and damping ratio of zero or more.");
    owner.changeSimulation().setJointValue(id, Simulation2D::JointValue::Hertz, hertz);
}

float Joint2D::getDampingRatio() const {
    const World2D& owner = checkedWorld({Type::Distance, Type::Revolute, Type::Prismatic, Type::Wheel, Type::Mouse, Type::Motor, Type::Weld}, "Only distance, revolute, prismatic, wheel, mouse, motor and weld joints have a spring.");
    return owner.getSimulation().getJointValue(id, Simulation2D::JointValue::DampingRatio);
}

void Joint2D::setDampingRatio(float value) {
    World2D& owner = checkedWorld({Type::Distance, Type::Revolute, Type::Prismatic, Type::Wheel, Type::Mouse, Type::Motor, Type::Weld}, "Only distance, revolute, prismatic, wheel, mouse, motor and weld joints have a spring.");
    const float ratio = ValueValidator2D::checkNotNegative(value, "A joint spring needs a finite stiffness and damping ratio of zero or more.");
    owner.changeSimulation().setJointValue(id, Simulation2D::JointValue::DampingRatio, ratio);
}

float Joint2D::getLength() const {
    return checkedWorld({Type::Distance}, "Only distance joints have a length.").getSimulation().getJointValue(id, Simulation2D::JointValue::Length);
}

void Joint2D::setLength(float value) {
    World2D& owner = checkedWorld({Type::Distance}, "Only distance joints have a length.");
    if (!(value / owner.getPixelsPerMeter() >= World2D::kMinJointLength)) {
        throw std::invalid_argument("A distance joint needs a length of at least 0.005 meters.");
    }

    owner.changeSimulation().setJointValue(id, Simulation2D::JointValue::Length, value);
}

float Joint2D::getTargetAngle() const {
    return checkedWorld({Type::Revolute}, "Only revolute joints have a target angle.").getSimulation().getJointValue(id, Simulation2D::JointValue::TargetAngle);
}

void Joint2D::setTargetAngle(float value) {
    checkedWorld({Type::Revolute}, "Only revolute joints have a target angle.").changeSimulation().setJointValue(id, Simulation2D::JointValue::TargetAngle, value);
}

float Joint2D::getTargetTranslation() const {
    return checkedWorld({Type::Prismatic}, "Only prismatic joints have a target translation.").getSimulation().getJointValue(id, Simulation2D::JointValue::TargetTranslation);
}

void Joint2D::setTargetTranslation(float value) {
    checkedWorld({Type::Prismatic}, "Only prismatic joints have a target translation.").changeSimulation().setJointValue(id, Simulation2D::JointValue::TargetTranslation, value);
}

math::Vec2 Joint2D::getLinearOffset() const {
    return checkedWorld({Type::Motor}, "Only motor joints have offsets.").getSimulation().getJointVector(id, Simulation2D::JointVector::LinearOffset);
}

void Joint2D::setLinearOffset(math::Vec2 value) {
    checkedWorld({Type::Motor}, "Only motor joints have offsets.").changeSimulation().setJointVector(id, Simulation2D::JointVector::LinearOffset, value);
}

float Joint2D::getAngularOffset() const {
    return checkedWorld({Type::Motor}, "Only motor joints have offsets.").getSimulation().getJointValue(id, Simulation2D::JointValue::AngularOffset);
}

void Joint2D::setAngularOffset(float value) {
    checkedWorld({Type::Motor}, "Only motor joints have offsets.").changeSimulation().setJointValue(id, Simulation2D::JointValue::AngularOffset, value);
}

} // namespace haylen::physics2d
