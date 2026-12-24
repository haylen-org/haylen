#include "haylen/3d/physics/Joint3D.hpp"

#include <algorithm>
#include <cmath>
#include <format>
#include <stdexcept>
#include <string>

#include "3d/physics/JointValidator3D.hpp"
#include "3d/physics/WorldSlots3D.hpp"
#include "haylen/3d/physics/PhysicsWorld3D.hpp"
#include "haylen/3d/physics/Simulation3D.hpp"
#include "haylen/math/AngleLimit.hpp"

namespace haylen::physics3d {

// The values that only some types of joint hold stay out of the inspector, which lists every joint alike, since reading one on a joint of another type throws.
void Joint3D::describe(core::TypeBuilder<Joint3D>& type) {
    const core::TypeDescriptor::Flags kept{.serialize = true, .inspect = true};
    const core::TypeDescriptor::Flags animated{.serialize = true, .animate = true};
    type.name("Joint3D");
    type.validity<&Joint3D::isValid>();
    type.property<&Joint3D::getType>("type", {.flags = {.inspect = true}});
    type.property<&Joint3D::isEnabled, &Joint3D::setEnabled>("enabled", {.flags = kept});
    type.property<&Joint3D::getPriority, &Joint3D::setPriority>("priority", {.flags = kept});
    type.property<&Joint3D::getBreakForce, &Joint3D::setBreakForce>("breakForce", {.flags = kept, .unit = "newtons"});
    type.property<&Joint3D::getBreakTorque, &Joint3D::setBreakTorque>("breakTorque", {.flags = kept, .unit = "newton meters"});
    type.property<&Joint3D::getLower>("lower");
    type.property<&Joint3D::getUpper>("upper");
    type.property<&Joint3D::getFriction, &Joint3D::setFriction>("friction", {.flags = animated});
    type.property<&Joint3D::getHalfConeAngle, &Joint3D::setHalfConeAngle>("halfConeAngle", {.flags = animated, .unit = "radians"});
    type.property<&Joint3D::getPlaneHalfConeAngle, &Joint3D::setPlaneHalfConeAngle>("planeHalfConeAngle", {.flags = animated, .unit = "radians"});
    type.property<&Joint3D::getTargetRotation, &Joint3D::setTargetRotation>("targetRotation", {.flags = animated});
    type.property<&Joint3D::getTargetAngularVelocity, &Joint3D::setTargetAngularVelocity>("targetAngularVelocity", {.flags = animated, .unit = "radians per second"});
    type.property<&Joint3D::getAngle>("angle", {.unit = "radians"});
    type.property<&Joint3D::getPosition>("position", {.unit = "meters"});
    type.property<&Joint3D::getLength>("length", {.unit = "meters"});
    type.property<&Joint3D::getFraction>("fraction");
}

PhysicsWorld3D& Joint3D::checkedWorld() const {
    if (world == nullptr || !WorldSlots3D::isLive(key)) {
        throw std::logic_error("The 3D physics world of the joint was destroyed.");
    }

    if (!world->getSimulation().isJointValid(id)) {
        throw std::logic_error("The 3D physics joint was destroyed.");
    }

    return *world;
}

PhysicsWorld3D& Joint3D::checkedWorld(std::initializer_list<Type> types, std::string_view member) const {
    PhysicsWorld3D& owner = checkedWorld();
    const Type type = owner.getSimulation().getJointType(id);
    if (std::ranges::find(types, type) != types.end()) {
        return owner;
    }

    std::string names;
    for (const Type each : types) {
        names += names.empty() ? std::format("\"{}\"", core::EnumNames<Type>::name(each)) : std::format(", \"{}\"", core::EnumNames<Type>::name(each));
    }

    throw std::logic_error(std::format("Only the joints {} have {}, and this joint is \"{}\".", names, member, core::EnumNames<Type>::name(type)));
}

bool Joint3D::isValid() const noexcept {
    return world != nullptr && WorldSlots3D::isLive(key) && world->simulation->isJointValid(id);
}

void Joint3D::destroy() {
    if (!isValid()) {
        return;
    }

    world->destroyJoint(id);
}

Joint3D::Type Joint3D::getType() const {
    return checkedWorld().getSimulation().getJointType(id);
}

Body3D Joint3D::getFirst() const {
    PhysicsWorld3D& owner = checkedWorld();
    return {&owner, key, owner.getSimulation().getJointBodies(id).first};
}

std::optional<Body3D> Joint3D::getSecond() const {
    PhysicsWorld3D& owner = checkedWorld();
    const std::optional<Simulation3D::BodyId> second = owner.getSimulation().getJointBodies(id).second;
    if (!second) {
        return std::nullopt;
    }

    return Body3D{&owner, key, *second};
}

bool Joint3D::isEnabled() const {
    return checkedWorld().getSimulation().isJointEnabled(id);
}

void Joint3D::setEnabled(bool value) {
    checkedWorld().changeSimulation().setJointEnabled(id, value);
}

int Joint3D::getPriority() const {
    return checkedWorld().getSimulation().getJointPriority(id);
}

void Joint3D::setPriority(int value) {
    PhysicsWorld3D& owner = checkedWorld();
    JointValidator3D::requirePriority(value);
    owner.changeSimulation().setJointPriority(id, value);
}

Joint3D::Load Joint3D::getLoad() const {
    return checkedWorld().getSimulation().getJointLoad(id);
}

std::optional<float> Joint3D::getBreakForce() const {
    return checkedWorld().getBreakLimits(id).force;
}

void Joint3D::setBreakForce(std::optional<float> value) {
    PhysicsWorld3D& owner = checkedWorld();
    JointValidator3D::requireBreakLimit(value);
    PhysicsWorld3D::BreakLimits limits = owner.getBreakLimits(id);
    limits.force = value;
    owner.setBreakLimits(id, limits);
}

std::optional<float> Joint3D::getBreakTorque() const {
    return checkedWorld().getBreakLimits(id).torque;
}

void Joint3D::setBreakTorque(std::optional<float> value) {
    PhysicsWorld3D& owner = checkedWorld();
    JointValidator3D::requireBreakLimit(value);
    PhysicsWorld3D::BreakLimits limits = owner.getBreakLimits(id);
    limits.torque = value;
    owner.setBreakLimits(id, limits);
}

float Joint3D::getLower() const {
    return checkedWorld({Type::Hinge, Type::Slider, Type::Distance, Type::SwingTwist, Type::Pulley}, "limits").getSimulation().getJointValue(id, Value::Lower);
}

float Joint3D::getUpper() const {
    return checkedWorld({Type::Hinge, Type::Slider, Type::Distance, Type::SwingTwist, Type::Pulley}, "limits").getSimulation().getJointValue(id, Value::Upper);
}

void Joint3D::setLimits(float lower, float upper) {
    PhysicsWorld3D& owner = checkedWorld({Type::Hinge, Type::Slider, Type::Distance, Type::SwingTwist, Type::Pulley}, "limits");
    const Type type = owner.changeSimulation().getJointType(id);
    JointValidator3D::requireLimits(type, lower, upper);
    owner.changeSimulation().setJointLimits(id, JointValidator3D::toExactLimit(type, lower), JointValidator3D::toExactLimit(type, upper));
}

Joint3D::Spring Joint3D::getLimitSpring() const {
    return checkedWorld({Type::Hinge, Type::Slider, Type::Distance}, "a limit spring").getSimulation().getLimitSpring(id);
}

void Joint3D::setLimitSpring(const Spring& value) {
    PhysicsWorld3D& owner = checkedWorld({Type::Hinge, Type::Slider, Type::Distance}, "a limit spring");
    JointValidator3D::requireSpring(value);
    owner.changeSimulation().setLimitSpring(id, value);
}

float Joint3D::getFriction() const {
    return checkedWorld({Type::Hinge, Type::Slider, Type::SwingTwist, Type::Path}, "friction").getSimulation().getJointValue(id, Value::Friction);
}

void Joint3D::setFriction(float value) {
    PhysicsWorld3D& owner = checkedWorld({Type::Hinge, Type::Slider, Type::SwingTwist, Type::Path}, "friction");
    JointValidator3D::requireNonNegative("friction", value);
    owner.changeSimulation().setJointValue(id, Value::Friction, value);
}

float Joint3D::getHalfConeAngle() const {
    return checkedWorld({Type::Cone, Type::SwingTwist}, "a cone").getSimulation().getJointValue(id, Value::HalfConeAngle);
}

void Joint3D::setHalfConeAngle(float value) {
    PhysicsWorld3D& owner = checkedWorld({Type::Cone, Type::SwingTwist}, "a cone");
    JointValidator3D::requireConeAngle(value);
    owner.changeSimulation().setJointValue(id, Value::HalfConeAngle, math::AngleLimit::halfTurn().toExact(value));
}

float Joint3D::getPlaneHalfConeAngle() const {
    return checkedWorld({Type::SwingTwist}, "a plane cone").getSimulation().getJointValue(id, Value::PlaneHalfConeAngle);
}

void Joint3D::setPlaneHalfConeAngle(float value) {
    PhysicsWorld3D& owner = checkedWorld({Type::SwingTwist}, "a plane cone");
    JointValidator3D::requireConeAngle(value);
    owner.changeSimulation().setJointValue(id, Value::PlaneHalfConeAngle, math::AngleLimit::halfTurn().toExact(value));
}

float Joint3D::getRatio() const {
    return checkedWorld({Type::Gear, Type::RackAndPinion, Type::Pulley}, "a ratio").getSimulation().getJointValue(id, Value::Ratio);
}

float Joint3D::getAngle() const {
    return checkedWorld({Type::Hinge}, "an angle").getSimulation().getJointValue(id, Value::Angle);
}

float Joint3D::getPosition() const {
    return checkedWorld({Type::Slider}, "a position").getSimulation().getJointValue(id, Value::Position);
}

float Joint3D::getLength() const {
    return checkedWorld({Type::Distance}, "a length").getSimulation().getJointValue(id, Value::Length);
}

float Joint3D::getFraction() const {
    return checkedWorld({Type::Path}, "a fraction").getSimulation().getJointValue(id, Value::Fraction);
}

Joint3D::Motor Joint3D::getMotor(MotorSlot slot) const {
    PhysicsWorld3D& owner = checkedWorld();
    JointValidator3D::requireMotorSlot(owner.getSimulation().getJointType(id), slot);
    return owner.getSimulation().getJointMotor(id, slot);
}

void Joint3D::setMotor(const Motor& value, MotorSlot slot) {
    PhysicsWorld3D& owner = checkedWorld();
    const Type type = owner.changeSimulation().getJointType(id);
    JointValidator3D::requireMotorSlot(type, slot);
    JointValidator3D::requireMotor(type, value);
    if (slot == MotorSlot::RotationX || slot == MotorSlot::RotationY || slot == MotorSlot::RotationZ) {
        JointValidator3D::requireTurnMotor(value);
    }

    owner.changeSimulation().setJointMotor(id, slot, value);
}

math::Quat Joint3D::getTargetRotation() const {
    return checkedWorld({Type::SwingTwist, Type::SixDof}, "a target rotation").getSimulation().getTargetRotation(id);
}

void Joint3D::setTargetRotation(const math::Quat& value) {
    PhysicsWorld3D& owner = checkedWorld({Type::SwingTwist, Type::SixDof}, "a target rotation");
    JointValidator3D::requireRotation("target rotation", value);
    owner.changeSimulation().setTargetRotation(id, value.getNormalized());
}

math::Vec3 Joint3D::getTargetAngularVelocity() const {
    return checkedWorld({Type::SwingTwist}, "a target angular velocity").getSimulation().getTargetAngularVelocity(id);
}

void Joint3D::setTargetAngularVelocity(math::Vec3 value) {
    PhysicsWorld3D& owner = checkedWorld({Type::SwingTwist}, "a target angular velocity");
    JointValidator3D::requireFinite("target angular velocity", value);
    owner.changeSimulation().setTargetAngularVelocity(id, value);
}

Joint3D::AxisSettings Joint3D::getAxis(Axis axis) const {
    return checkedWorld({Type::SixDof}, "axes of their own").getSimulation().getJointAxis(id, axis);
}

void Joint3D::setAxis(Axis axis, const AxisSettings& value) {
    PhysicsWorld3D& owner = checkedWorld({Type::SixDof}, "axes of their own");
    JointValidator3D::requireAxis(axis, value);
    owner.changeSimulation().setJointAxis(id, axis, JointValidator3D::toExact(axis, value));
}

} // namespace haylen::physics3d
