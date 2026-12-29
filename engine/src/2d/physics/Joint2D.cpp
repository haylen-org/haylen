#include "haylen/2d/physics/Joint2D.hpp"

#include <algorithm>
#include <cmath>
#include <limits>
#include <stdexcept>

#include "2d/physics/JointValidator2D.hpp"
#include "2d/physics/ValueValidator2D.hpp"
#include "2d/physics/WorldSlots2D.hpp"
#include "haylen/2d/physics/Body2D.hpp"
#include "haylen/2d/physics/PhysicsWorld2D.hpp"
#include "haylen/core/TypeDescriptor.hpp"

namespace haylen::physics2d {

Joint2D::Joint2D(PhysicsWorld2D* owner, std::uint64_t handle) noexcept : world(owner), worldKey(owner != nullptr ? owner->key : 0), id(handle) {}

void Joint2D::describe(core::TypeBuilder<Joint2D>& type) {
    const core::TypeDescriptor::Flags kept{.serialize = true, .inspect = true};
    const core::TypeDescriptor::Flags animated{.serialize = true, .animate = true};
    const core::TypeDescriptor::Flags shown{.inspect = true};
    type.name("Joint2D");
    type.validity<&Joint2D::isValid>();
    type.property<&Joint2D::getType>("type", {.flags = shown});
    type.property<&Joint2D::isEnabled, &Joint2D::setEnabled>("enabled", {.flags = kept});
    type.property<&Joint2D::getPoint>("point", {.flags = shown});
    type.property<&Joint2D::getSecondPoint>("secondPoint", {.flags = shown});
    type.property<&Joint2D::getLinearSeparation>("linearSeparation", {.flags = shown});
    type.property<&Joint2D::getAngularSeparation>("angularSeparation", {.flags = shown, .unit = "radians"});
    type.property<&Joint2D::getBreakForce, &Joint2D::setBreakForce>("breakForce", {.flags = kept});
    type.property<&Joint2D::getBreakTorque, &Joint2D::setBreakTorque>("breakTorque", {.flags = kept});
    type.property<&Joint2D::getTarget, &Joint2D::setTarget>("target", {.flags = animated});
    type.property<&Joint2D::getAngle>("angle", {.unit = "radians"});
    type.property<&Joint2D::getPosition>("position");
    type.property<&Joint2D::getLength>("length");
    type.property<&Joint2D::getLower>("lower");
    type.property<&Joint2D::getUpper>("upper");
    type.property<&Joint2D::getMotorForce>("motorForce");
    type.property<&Joint2D::getMotorTorque>("motorTorque");
    type.property<&Joint2D::getFriction, &Joint2D::setFriction>("friction", {.flags = animated});
    type.property<&Joint2D::getRestLength, &Joint2D::setRestLength>("restLength", {.flags = animated});
    type.property<&Joint2D::getLinearOffset, &Joint2D::setLinearOffset>("linearOffset", {.flags = animated});
    type.property<&Joint2D::getAngularOffset, &Joint2D::setAngularOffset>("angularOffset", {.flags = animated, .unit = "radians"});
}

PhysicsWorld2D& Joint2D::checkedWorld() const {
    if (world != nullptr && !WorldSlots2D::isLive(worldKey)) {
        throw std::logic_error("The physics world of the joint was destroyed.");
    }

    if (!isValid()) {
        throw std::logic_error("The physics joint was destroyed.");
    }

    return *world;
}

PhysicsWorld2D& Joint2D::checkedWorld(std::initializer_list<Type> types, const char* message) const {
    PhysicsWorld2D& owner = checkedWorld();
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

Body2D Joint2D::getFirst() const {
    PhysicsWorld2D& owner = checkedWorld();
    return {&owner, owner.getSimulation().getJointBodies(id).first};
}

std::optional<Body2D> Joint2D::getSecond() const {
    PhysicsWorld2D& owner = checkedWorld();
    const std::optional<Simulation2D::BodyId> second = owner.getSimulation().getJointBodies(id).second;
    if (!second) {
        return std::nullopt;
    }

    return Body2D(&owner, *second);
}

math::Vec2 Joint2D::getPoint() const {
    return checkedWorld().getSimulation().getJointVector(id, Simulation2D::JointVector::Point);
}

math::Vec2 Joint2D::getSecondPoint() const {
    return checkedWorld().getSimulation().getJointVector(id, Simulation2D::JointVector::SecondPoint);
}

bool Joint2D::isEnabled() const {
    return checkedWorld().getSimulation().isJointEnabled(id);
}

void Joint2D::setEnabled(bool value) {
    checkedWorld().changeSimulation().setJointEnabled(id, value);
}

Joint2D::Load Joint2D::getLoad() const {
    return checkedWorld().getSimulation().getJointLoad(id);
}

float Joint2D::getLinearSeparation() const {
    return checkedWorld().getSimulation().getJointValue(id, Simulation2D::JointValue::LinearSeparation);
}

float Joint2D::getAngularSeparation() const {
    return checkedWorld().getSimulation().getJointValue(id, Simulation2D::JointValue::AngularSeparation);
}

Joint2D::Spring Joint2D::getConstraintSpring() const {
    return checkedWorld().getSimulation().getConstraintSpring(id);
}

void Joint2D::setConstraintSpring(const Spring& value) {
    Simulation2D& simulation = checkedWorld().changeSimulation();
    JointValidator2D::checkConstraintSpring(value);
    simulation.setConstraintSpring(id, value);
}

// A joint without a break limit holds an infinite one in the simulation.
std::optional<float> Joint2D::getBreakForce() const {
    const float limit = checkedWorld().getSimulation().getJointValue(id, Simulation2D::JointValue::BreakForce);
    return std::isinf(limit) ? std::nullopt : std::optional(limit);
}

void Joint2D::setBreakForce(std::optional<float> value) {
    Simulation2D& simulation = checkedWorld().changeSimulation();
    JointValidator2D::checkBreakLimit(value);
    simulation.setJointValue(id, Simulation2D::JointValue::BreakForce, value.value_or(std::numeric_limits<float>::infinity()));
}

std::optional<float> Joint2D::getBreakTorque() const {
    const float limit = checkedWorld().getSimulation().getJointValue(id, Simulation2D::JointValue::BreakTorque);
    return std::isinf(limit) ? std::nullopt : std::optional(limit);
}

void Joint2D::setBreakTorque(std::optional<float> value) {
    Simulation2D& simulation = checkedWorld().changeSimulation();
    JointValidator2D::checkBreakLimit(value);
    simulation.setJointValue(id, Simulation2D::JointValue::BreakTorque, value.value_or(std::numeric_limits<float>::infinity()));
}

math::Vec2 Joint2D::getTarget() const {
    return checkedWorld({Type::Target}, "Only target joints have a target.").getSimulation().getJointVector(id, Simulation2D::JointVector::Target);
}

void Joint2D::setTarget(math::Vec2 value) {
    PhysicsWorld2D& owner = checkedWorld({Type::Target}, "Only target joints have a target.");
    ValueValidator2D::checkFinite(value, "A target joint needs a finite target.");
    owner.changeSimulation().setJointVector(id, Simulation2D::JointVector::Target, value);
}

float Joint2D::getAngle() const {
    return checkedWorld({Type::Hinge}, "Only hinges have an angle.").getSimulation().getJointValue(id, Simulation2D::JointValue::Angle);
}

float Joint2D::getPosition() const {
    return checkedWorld({Type::Slider}, "Only sliders have a position.").getSimulation().getJointValue(id, Simulation2D::JointValue::Position);
}

float Joint2D::getLength() const {
    return checkedWorld({Type::Distance}, "Only distance joints have a length.").getSimulation().getJointValue(id, Simulation2D::JointValue::Length);
}

float Joint2D::getLower() const {
    const PhysicsWorld2D& owner = checkedWorld({Type::Hinge, Type::Slider, Type::Wheel, Type::Distance}, "Only hinges, sliders, wheels and distance joints have limits.");
    return owner.getSimulation().getJointValue(id, Simulation2D::JointValue::Lower);
}

float Joint2D::getUpper() const {
    const PhysicsWorld2D& owner = checkedWorld({Type::Hinge, Type::Slider, Type::Wheel, Type::Distance}, "Only hinges, sliders, wheels and distance joints have limits.");
    return owner.getSimulation().getJointValue(id, Simulation2D::JointValue::Upper);
}

void Joint2D::setLimits(float lower, float upper) {
    PhysicsWorld2D& owner = checkedWorld({Type::Hinge, Type::Slider, Type::Wheel, Type::Distance}, "Only hinges, sliders, wheels and distance joints have limits.");
    JointValidator2D::checkLimits(getType(), lower, upper);
    owner.changeSimulation().setJointLimits(id, lower, upper);
}

Joint2D::Motor Joint2D::getMotor() const {
    const PhysicsWorld2D& owner = checkedWorld({Type::Hinge, Type::Slider, Type::Wheel, Type::Distance, Type::Target, Type::Motor}, "Only hinges, sliders, wheels, distance joints, target joints and motor joints have a motor.");
    return owner.getSimulation().getJointMotor(id);
}

void Joint2D::setMotor(const Motor& value) {
    PhysicsWorld2D& owner = checkedWorld({Type::Hinge, Type::Slider, Type::Wheel, Type::Distance, Type::Target, Type::Motor}, "Only hinges, sliders, wheels, distance joints, target joints and motor joints have a motor.");
    JointValidator2D::checkMotor(getType(), value);
    owner.changeSimulation().setJointMotor(id, value);
}

float Joint2D::getMotorForce() const {
    const PhysicsWorld2D& owner = checkedWorld({Type::Slider, Type::Distance}, "Only sliders and distance joints report a motor force.");
    return owner.getSimulation().getJointValue(id, Simulation2D::JointValue::MotorForce);
}

float Joint2D::getMotorTorque() const {
    const PhysicsWorld2D& owner = checkedWorld({Type::Hinge, Type::Wheel}, "Only hinges and wheels report a motor torque.");
    return owner.getSimulation().getJointValue(id, Simulation2D::JointValue::MotorTorque);
}

Joint2D::Spring Joint2D::getSpring() const {
    const PhysicsWorld2D& owner = checkedWorld({Type::Fixed, Type::Distance, Type::Wheel, Type::Target, Type::Motor}, "Only fixed, distance, wheel, target and motor joints have a spring.");
    return owner.getSimulation().getJointSpring(id);
}

void Joint2D::setSpring(const Spring& value) {
    PhysicsWorld2D& owner = checkedWorld({Type::Fixed, Type::Distance, Type::Wheel, Type::Target, Type::Motor}, "Only fixed, distance, wheel, target and motor joints have a spring.");
    JointValidator2D::checkSpring(value);
    owner.changeSimulation().setJointSpring(id, value);
}

float Joint2D::getFriction() const {
    return checkedWorld({Type::Hinge, Type::Slider}, "Only hinges and sliders have a friction.").getSimulation().getJointValue(id, Simulation2D::JointValue::Friction);
}

void Joint2D::setFriction(float value) {
    PhysicsWorld2D& owner = checkedWorld({Type::Hinge, Type::Slider}, "Only hinges and sliders have a friction.");
    JointValidator2D::checkFriction(value);
    owner.changeSimulation().setJointValue(id, Simulation2D::JointValue::Friction, value);
}

float Joint2D::getRestLength() const {
    return checkedWorld({Type::Distance}, "Only distance joints have a rest length.").getSimulation().getJointValue(id, Simulation2D::JointValue::RestLength);
}

void Joint2D::setRestLength(float value) {
    PhysicsWorld2D& owner = checkedWorld({Type::Distance}, "Only distance joints have a rest length.");
    JointValidator2D::checkRestLength(value, owner.getPixelsPerMeter());
    owner.changeSimulation().setJointValue(id, Simulation2D::JointValue::RestLength, value);
}

math::Vec2 Joint2D::getLinearOffset() const {
    return checkedWorld({Type::Motor}, "Only motor joints have offsets.").getSimulation().getJointVector(id, Simulation2D::JointVector::LinearOffset);
}

void Joint2D::setLinearOffset(math::Vec2 value) {
    PhysicsWorld2D& owner = checkedWorld({Type::Motor}, "Only motor joints have offsets.");
    ValueValidator2D::checkFinite(value, "A motor joint needs a finite linear offset.");
    owner.changeSimulation().setJointVector(id, Simulation2D::JointVector::LinearOffset, value);
}

float Joint2D::getAngularOffset() const {
    return checkedWorld({Type::Motor}, "Only motor joints have offsets.").getSimulation().getJointValue(id, Simulation2D::JointValue::AngularOffset);
}

void Joint2D::setAngularOffset(float value) {
    PhysicsWorld2D& owner = checkedWorld({Type::Motor}, "Only motor joints have offsets.");
    ValueValidator2D::checkFinite(value, "A motor joint needs a finite angular offset.");
    owner.changeSimulation().setJointValue(id, Simulation2D::JointValue::AngularOffset, value);
}

} // namespace haylen::physics2d
