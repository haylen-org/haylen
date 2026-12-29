#include "haylen/3d/physics/Body3D.hpp"

#include <algorithm>
#include <cmath>
#include <format>
#include <stdexcept>

#include "3d/physics/WorldSlots3D.hpp"
#include "haylen/3d/physics/PhysicsWorld3D.hpp"
#include "haylen/3d/physics/Simulation3D.hpp"

namespace haylen::physics3d {

const Body3D::PushOptions Body3D::kDefaultPush{};

void Body3D::describe(core::TypeBuilder<Body3D>& type) {
    const core::TypeDescriptor::Flags kept{.serialize = true, .inspect = true};
    const core::TypeDescriptor::Flags moving{.serialize = true, .animate = true, .inspect = true};
    const core::TypeDescriptor::Flags shown{.inspect = true};
    type.name("Body3D");
    type.validity<&Body3D::isValid>();
    type.property<&Body3D::getType, &Body3D::setType>("type", {.flags = kept});
    type.property<&Body3D::getMotionQuality, &Body3D::setMotionQuality>("motionQuality", {.flags = kept});
    type.property<&Body3D::getPosition, &Body3D::setPosition>("position", {.flags = moving, .unit = "meters"});
    type.property<&Body3D::getRotation, &Body3D::setRotation>("rotation", {.flags = moving});
    type.property<&Body3D::getLinearVelocity, &Body3D::setLinearVelocity>("linearVelocity", {.flags = moving, .unit = "meters per second"});
    type.property<&Body3D::getAngularVelocity, &Body3D::setAngularVelocity>("angularVelocity", {.flags = moving, .unit = "radians per second"});
    type.property<&Body3D::getMass, &Body3D::setMass>("mass", {.flags = moving, .unit = "kilograms"});
    type.property<&Body3D::getInertia, &Body3D::setInertia>("inertia", {.flags = kept, .unit = "kilogram square meters"});
    type.property<&Body3D::getCenterOfMass, &Body3D::setCenterOfMass>("centerOfMass", {.flags = kept, .unit = "meters"});
    type.property<&Body3D::getWorldCenter>("worldCenter", {.flags = shown, .unit = "meters"});
    type.property<&Body3D::getLinearDamping, &Body3D::setLinearDamping>("linearDamping", {.flags = moving});
    type.property<&Body3D::getAngularDamping, &Body3D::setAngularDamping>("angularDamping", {.flags = moving});
    type.property<&Body3D::getMaxLinearSpeed, &Body3D::setMaxLinearSpeed>("maxLinearSpeed", {.flags = moving, .unit = "meters per second"});
    type.property<&Body3D::getMaxAngularSpeed, &Body3D::setMaxAngularSpeed>("maxAngularSpeed", {.flags = moving, .unit = "radians per second"});
    type.property<&Body3D::getFriction, &Body3D::setFriction>("friction", {.flags = moving});
    type.property<&Body3D::getRestitution, &Body3D::setRestitution>("restitution", {.flags = moving});
    type.property<&Body3D::getGravityScale, &Body3D::setGravityScale>("gravityScale", {.flags = moving});
    type.property<&Body3D::getFrictionCombine, &Body3D::setFrictionCombine>("frictionCombine", {.flags = kept});
    type.property<&Body3D::getRestitutionCombine, &Body3D::setRestitutionCombine>("restitutionCombine", {.flags = kept});
    type.property<&Body3D::isSleepEnabled, &Body3D::setSleepEnabled>("sleepEnabled", {.flags = kept});
    type.property<&Body3D::isAwake, &Body3D::setAwake>("awake", {.flags = shown});
    type.property<&Body3D::isSensor, &Body3D::setSensor>("sensor", {.flags = kept});
    type.property<&Body3D::isCollidingWithStatic, &Body3D::setCollideWithStatic>("collideWithStatic", {.flags = kept});
    type.property<&Body3D::hasEnhancedInternalEdgeRemoval, &Body3D::setEnhancedInternalEdgeRemoval>("enhancedInternalEdgeRemoval", {.flags = kept});
    type.property<&Body3D::isEnabled, &Body3D::setEnabled>("enabled", {.flags = kept});
    type.method<&Body3D::getVelocityAt>("velocityAt");
}

void Body3D::requireNonNegative(std::string_view what, float value) {
    if (!std::isfinite(value) || value < 0.0F) {
        throw std::invalid_argument(std::format("The {} of a 3D body must be a finite number of zero or more.", what));
    }
}

void Body3D::requireFinite(std::string_view what, float value) {
    if (!std::isfinite(value)) {
        throw std::invalid_argument(std::format("The {} of a 3D body must be a finite number.", what));
    }
}

void Body3D::requireFinite(std::string_view what, math::Vec3 value) {
    if (!value.isFinite()) {
        throw std::invalid_argument(std::format("The {} of a 3D body must be a vector of three finite numbers.", what));
    }
}

bool Body3D::holdsPlace(math::Vec3 value) noexcept {
    return std::abs(value.x) <= kMaxCoordinate && std::abs(value.y) <= kMaxCoordinate && std::abs(value.z) <= kMaxCoordinate;
}

bool Body3D::holdsMass(float value) noexcept {
    return value >= kMinMass && value <= kMaxMass;
}

void Body3D::requirePlace(std::string_view what, math::Vec3 value) {
    if (!holdsPlace(value)) {
        throw std::invalid_argument(std::format("The {} of a 3D body must be a point of three finite numbers within a billion kilometers of the origin.", what));
    }
}

void Body3D::requireMass(float value) {
    if (!holdsMass(value)) {
        throw std::invalid_argument("The mass of a 3D body must be a number from 1e-9 to 1e15 kilograms.");
    }
}

void Body3D::requireInertia(math::Vec3 value) {
    const auto inside = [](float axis) { return axis >= kMinInertia && axis <= kMaxInertia; };
    if (!inside(value.x) || !inside(value.y) || !inside(value.z)) {
        throw std::invalid_argument("The inertia of a 3D body must be a vector of three numbers from 1e-20 to 1e20.");
    }
}

void Body3D::requireRotation(std::string_view what, const math::Quat& value) {
    const float length = value.getLength();
    if (!std::isfinite(length) || std::abs(length - 1.0F) > kRotationTolerance) {
        throw std::invalid_argument(std::format("The {} of a 3D body must be a rotation, a quaternion of length one.", what));
    }
}

void Body3D::requireSpeed(math::Vec3 velocity, float limit, std::string_view what, std::string_view option) {
    if (velocity.getLength() > limit) {
        throw std::invalid_argument(std::format("The {} of a 3D body is faster than its {} of {:.6g}. Raise the {} or give a slower velocity.", what, option, limit, option));
    }
}

void Body3D::requireTransform(const Transform& value) {
    requirePlace("position", value.position);
    requireRotation("rotation", value.rotation);
}

void Body3D::requireShape(const std::shared_ptr<const CollisionShape3D>& shape, Type type, std::string_view backend) {
    if (shape == nullptr) {
        throw std::invalid_argument("A 3D body needs a shape.");
    }

    if (shape->getBackendName() != backend) {
        throw std::invalid_argument(std::format("The shape of a 3D body was made by the 3D physics backend \"{}\", and the world takes only shapes of its own backend \"{}\".", shape->getBackendName(), backend));
    }

    if (type == Type::Dynamic && !shape->isSolid()) {
        throw std::invalid_argument(std::format("A dynamic 3D body needs a shape with a volume, and a {} has none. Make the body static or kinematic, or give it a convex hull or a compound of convex shapes.", core::EnumNames<CollisionShape3D::Kind>::name(shape->getKind())));
    }
}

void Body3D::requireFreeAxis(const MotionLocks& locks) {
    const bool everyAxis = locks.x && locks.y && locks.z && locks.rotationX && locks.rotationY && locks.rotationZ;
    if (everyAxis) {
        throw std::invalid_argument("A 3D body locked on every axis never moves. Make it static without locks, or leave one axis free.");
    }
}

void Body3D::Options::validate(std::string_view backend) const {
    requireShape(shape, type, backend);
    requireTransform({.position = position, .rotation = rotation});
    requireFinite("linear velocity", linearVelocity);
    requireFinite("angular velocity", angularVelocity);
    if (type == Type::Static && (!linearVelocity.isZero() || !angularVelocity.isZero())) {
        throw std::invalid_argument("A static 3D body never moves, so it takes no velocity. Make it kinematic to move it.");
    }

    requireFreeAxis(locks);
    if (mass) {
        requireMass(*mass);
    }

    if (inertia) {
        requireInertia(*inertia);
    }

    if (centerOfMass) {
        requirePlace("center of mass", *centerOfMass);
    }

    requireNonNegative("max linear speed", maxLinearSpeed);
    requireNonNegative("max angular speed", maxAngularSpeed);
    requireSpeed(linearVelocity, maxLinearSpeed, "linear velocity", "max linear speed");
    requireSpeed(angularVelocity, maxAngularSpeed, "angular velocity", "max angular speed");
    requireNonNegative("linear damping", linearDamping);
    requireNonNegative("angular damping", angularDamping);
    requireFinite("gravity scale", gravityScale);
    requireNonNegative("friction", friction);
    requireNonNegative("restitution", restitution);
}

PhysicsWorld3D& Body3D::checkedWorld() const {
    if (world == nullptr || !WorldSlots3D::isLive(key)) {
        throw std::logic_error("The 3D physics world of the body was destroyed.");
    }

    if (!world->getSimulation().isBodyValid(id)) {
        throw std::logic_error("The 3D physics body was destroyed.");
    }

    return *world;
}

bool Body3D::isValid() const noexcept {
    return world != nullptr && WorldSlots3D::isLive(key) && world->simulation->isBodyValid(id);
}

void Body3D::destroy() {
    if (!isValid()) {
        return;
    }

    requireOwnBody();
    world->changeSimulation().removeBody(id);
    world->forgetBody(id);
}

void Body3D::requireOwnBody() const {
    switch (world->getSimulation().getBodyOwner(id)) {
    case Simulation3D::BodyOwner::World:
        return;
    case Simulation3D::BodyOwner::Character:
        throw std::logic_error("The body of a 3D character belongs to the character. Change it through the character.");
    case Simulation3D::BodyOwner::Vehicle:
        throw std::logic_error("The body of a 3D vehicle belongs to the vehicle. Change it through the vehicle.");
    case Simulation3D::BodyOwner::Articulation:
        throw std::logic_error("The link of a 3D articulation belongs to the articulation. Change it through the articulation.");
    }
}

void Body3D::requireDynamic(std::string_view action) const {
    if (getType() != Type::Dynamic) {
        throw std::logic_error(std::format("Only a dynamic 3D body {}.", action));
    }
}

void Body3D::requireMutableCompound() const {
    if (getShape()->getKind() != CollisionShape3D::Kind::MutableCompound) {
        throw std::logic_error("Only a 3D body whose shape is a mutable compound has children of its own.");
    }
}

Body3D::Type Body3D::getType() const {
    return checkedWorld().getSimulation().getBodyType(id);
}

void Body3D::setType(Type value) {
    Simulation3D& simulation = checkedWorld().changeSimulation();
    requireOwnBody();
    requireShape(simulation.getBodyShape(id), value, world->getBackendName());
    simulation.setBodyType(id, value);
}

Body3D::MotionQuality Body3D::getMotionQuality() const {
    return checkedWorld().getSimulation().getMotionQuality(id);
}

void Body3D::setMotionQuality(MotionQuality value) {
    checkedWorld().changeSimulation().setMotionQuality(id, value);
}

Body3D::MotionLocks Body3D::getMotionLocks() const {
    return checkedWorld().getSimulation().getMotionLocks(id);
}

void Body3D::setMotionLocks(const MotionLocks& value) {
    Simulation3D& simulation = checkedWorld().changeSimulation();
    requireFreeAxis(value);
    simulation.setMotionLocks(id, value);
}

math::Vec3 Body3D::getPosition() const {
    return getTransform().position;
}

math::Quat Body3D::getRotation() const {
    return getTransform().rotation;
}

Body3D::Transform Body3D::getTransform() const {
    return checkedWorld().getSimulation().getBodyTransform(id);
}

void Body3D::setPosition(math::Vec3 value) {
    setTransform({.position = value, .rotation = getRotation()});
}

void Body3D::setRotation(const math::Quat& value) {
    setTransform({.position = getPosition(), .rotation = value});
}

void Body3D::setTransform(const Transform& value) {
    PhysicsWorld3D& owner = checkedWorld();
    requireTransform(value);
    owner.changeSimulation().setBodyTransform(id, {.position = value.position, .rotation = value.rotation.getNormalized()});
    owner.restartMotion(id);
}

void Body3D::moveTo(const Transform& target, float seconds) {
    Simulation3D& simulation = checkedWorld().changeSimulation();
    requireTransform(target);
    if (!std::isfinite(seconds) || seconds <= 0.0F) {
        throw std::invalid_argument("A 3D body moves to a transform over a time above zero seconds.");
    }

    if (simulation.getBodyType(id) == Type::Static) {
        throw std::logic_error("A static 3D body never moves. Make it kinematic to move it to a transform.");
    }

    simulation.moveBody(id, {.position = target.position, .rotation = target.rotation.getNormalized()}, seconds);
}

math::Vec3 Body3D::getLinearVelocity() const {
    return checkedWorld().getSimulation().getBodyVector(id, Vector::LinearVelocity);
}

void Body3D::setLinearVelocity(math::Vec3 value) {
    Simulation3D& simulation = checkedWorld().changeSimulation();
    requireFinite("linear velocity", value);
    if (simulation.getBodyType(id) == Type::Static) {
        throw std::logic_error("A static 3D body never moves, so it takes no velocity. Make it kinematic to move it.");
    }

    requireSpeed(value, simulation.getBodyValue(id, Value::MaxLinearSpeed), "linear velocity", "max linear speed");
    simulation.setBodyVector(id, Vector::LinearVelocity, value);
}

math::Vec3 Body3D::getAngularVelocity() const {
    return checkedWorld().getSimulation().getBodyVector(id, Vector::AngularVelocity);
}

void Body3D::setAngularVelocity(math::Vec3 value) {
    Simulation3D& simulation = checkedWorld().changeSimulation();
    requireFinite("angular velocity", value);
    if (simulation.getBodyType(id) == Type::Static) {
        throw std::logic_error("A static 3D body never moves, so it takes no velocity. Make it kinematic to move it.");
    }

    requireSpeed(value, simulation.getBodyValue(id, Value::MaxAngularSpeed), "angular velocity", "max angular speed");
    simulation.setBodyVector(id, Vector::AngularVelocity, value);
}

math::Vec3 Body3D::getVelocityAt(math::Vec3 point) const {
    Simulation3D& simulation = checkedWorld().getSimulation();
    requireFinite("point", point);
    return simulation.getVelocityAt(id, point);
}

void Body3D::applyForce(math::Vec3 force, std::optional<math::Vec3> point, const PushOptions& options) {
    requireDynamic("takes forces");
    requireFinite("force", force);
    if (point) {
        requireFinite("point", *point);
    }

    world->changeSimulation().pushBody(id, Push::Force, force, point, options.wake);
}

void Body3D::applyImpulse(math::Vec3 impulse, std::optional<math::Vec3> point) {
    requireDynamic("takes impulses");
    requireFinite("impulse", impulse);
    if (point) {
        requireFinite("point", *point);
    }

    world->changeSimulation().pushBody(id, Push::Impulse, impulse, point, true);
}

void Body3D::applyTorque(math::Vec3 torque, const PushOptions& options) {
    requireDynamic("takes torques");
    requireFinite("torque", torque);
    world->changeSimulation().pushBody(id, Push::Torque, torque, std::nullopt, options.wake);
}

void Body3D::applyAngularImpulse(math::Vec3 impulse) {
    requireDynamic("takes angular impulses");
    requireFinite("angular impulse", impulse);
    world->changeSimulation().pushBody(id, Push::AngularImpulse, impulse, std::nullopt, true);
}

bool Body3D::applyBuoyancy(const Water& water, float seconds, const PushOptions& options) {
    requireDynamic("floats");
    requireFinite("surface", water.surface);
    requireFinite("flow", water.flow);
    if (!water.normal.isFinite() || water.normal.isZero()) {
        throw std::invalid_argument("The normal of the surface of water must be a vector of finite numbers that is not zero.");
    }

    requireNonNegative("buoyancy", water.buoyancy);
    requireNonNegative("linear drag in water", water.linearDrag);
    requireNonNegative("angular drag in water", water.angularDrag);
    if (!std::isfinite(seconds) || seconds <= 0.0F) {
        throw std::invalid_argument("A 3D body floats for a time above zero seconds.");
    }

    PhysicsWorld3D& owner = checkedWorld();
    const Water level{.surface = water.surface, .normal = water.normal.getNormalized(), .buoyancy = water.buoyancy, .linearDrag = water.linearDrag, .angularDrag = water.angularDrag, .flow = water.flow};
    return owner.changeSimulation().applyBuoyancy(id, level, owner.getGravity(), seconds, options.wake);
}

float Body3D::getMass() const {
    return checkedWorld().getSimulation().getBodyValue(id, Value::Mass);
}

void Body3D::setMass(float value) {
    Simulation3D& simulation = checkedWorld().changeSimulation();
    requireMass(value);
    simulation.setBodyValue(id, Value::Mass, value);
}

math::Vec3 Body3D::getInertia() const {
    return checkedWorld().getSimulation().getBodyVector(id, Vector::Inertia);
}

void Body3D::setInertia(math::Vec3 value) {
    Simulation3D& simulation = checkedWorld().changeSimulation();
    requireInertia(value);
    simulation.setBodyVector(id, Vector::Inertia, value);
}

math::Vec3 Body3D::getCenterOfMass() const {
    return checkedWorld().getSimulation().getBodyVector(id, Vector::CenterOfMass);
}

void Body3D::setCenterOfMass(math::Vec3 value) {
    Simulation3D& simulation = checkedWorld().changeSimulation();
    requirePlace("center of mass", value);
    simulation.setBodyVector(id, Vector::CenterOfMass, value);
}

void Body3D::resetMass() {
    checkedWorld().changeSimulation().resetMass(id);
}

math::Mat3 Body3D::getInverseInertia() const {
    requireDynamic("has an inverse inertia");
    return checkedWorld().getSimulation().getBodyInverseInertia(id);
}

math::Vec3 Body3D::getWorldCenter() const {
    return checkedWorld().getSimulation().getBodyVector(id, Vector::WorldCenter);
}

float Body3D::getLinearDamping() const {
    return checkedWorld().getSimulation().getBodyValue(id, Value::LinearDamping);
}

void Body3D::setLinearDamping(float value) {
    Simulation3D& simulation = checkedWorld().changeSimulation();
    requireNonNegative("linear damping", value);
    simulation.setBodyValue(id, Value::LinearDamping, value);
}

float Body3D::getAngularDamping() const {
    return checkedWorld().getSimulation().getBodyValue(id, Value::AngularDamping);
}

void Body3D::setAngularDamping(float value) {
    Simulation3D& simulation = checkedWorld().changeSimulation();
    requireNonNegative("angular damping", value);
    simulation.setBodyValue(id, Value::AngularDamping, value);
}

float Body3D::getMaxLinearSpeed() const {
    return checkedWorld().getSimulation().getBodyValue(id, Value::MaxLinearSpeed);
}

void Body3D::setMaxLinearSpeed(float value) {
    Simulation3D& simulation = checkedWorld().changeSimulation();
    requireNonNegative("max linear speed", value);
    simulation.setBodyValue(id, Value::MaxLinearSpeed, value);
}

float Body3D::getMaxAngularSpeed() const {
    return checkedWorld().getSimulation().getBodyValue(id, Value::MaxAngularSpeed);
}

void Body3D::setMaxAngularSpeed(float value) {
    Simulation3D& simulation = checkedWorld().changeSimulation();
    requireNonNegative("max angular speed", value);
    simulation.setBodyValue(id, Value::MaxAngularSpeed, value);
}

float Body3D::getFriction() const {
    return checkedWorld().getSimulation().getBodyValue(id, Value::Friction);
}

void Body3D::setFriction(float value) {
    Simulation3D& simulation = checkedWorld().changeSimulation();
    requireNonNegative("friction", value);
    simulation.setBodyValue(id, Value::Friction, value);
}

float Body3D::getRestitution() const {
    return checkedWorld().getSimulation().getBodyValue(id, Value::Restitution);
}

void Body3D::setRestitution(float value) {
    Simulation3D& simulation = checkedWorld().changeSimulation();
    requireNonNegative("restitution", value);
    simulation.setBodyValue(id, Value::Restitution, value);
}

float Body3D::getGravityScale() const {
    return checkedWorld().getSimulation().getBodyValue(id, Value::GravityScale);
}

void Body3D::setGravityScale(float value) {
    Simulation3D& simulation = checkedWorld().changeSimulation();
    requireFinite("gravity scale", value);
    simulation.setBodyValue(id, Value::GravityScale, value);
}

float Body3D::combine(CombineRule rule, float first, float second) noexcept {
    switch (rule) {
    case CombineRule::Minimum:
        return std::min(first, second);
    case CombineRule::Multiply:
        return first * second;
    case CombineRule::Maximum:
        return std::max(first, second);
    case CombineRule::Average:
        break;
    }

    return (first + second) * 0.5F;
}

Body3D::CombineRule Body3D::getFrictionCombine() const {
    return checkedWorld().getSimulation().getCombineRule(id, Material::Friction);
}

void Body3D::setFrictionCombine(CombineRule value) {
    checkedWorld().changeSimulation().setCombineRule(id, Material::Friction, value);
}

Body3D::CombineRule Body3D::getRestitutionCombine() const {
    return checkedWorld().getSimulation().getCombineRule(id, Material::Restitution);
}

void Body3D::setRestitutionCombine(CombineRule value) {
    checkedWorld().changeSimulation().setCombineRule(id, Material::Restitution, value);
}

bool Body3D::isSleepEnabled() const {
    return checkedWorld().getSimulation().hasBodyFlag(id, Flag::SleepEnabled);
}

void Body3D::setSleepEnabled(bool value) {
    checkedWorld().changeSimulation().setBodyFlag(id, Flag::SleepEnabled, value);
}

bool Body3D::isAwake() const {
    return checkedWorld().getSimulation().hasBodyFlag(id, Flag::Awake);
}

void Body3D::setAwake(bool value) {
    checkedWorld().changeSimulation().setBodyFlag(id, Flag::Awake, value);
}

bool Body3D::isSensor() const {
    return checkedWorld().getSimulation().hasBodyFlag(id, Flag::Sensor);
}

void Body3D::setSensor(bool value) {
    checkedWorld().changeSimulation().setBodyFlag(id, Flag::Sensor, value);
}

bool Body3D::isCollidingWithStatic() const {
    return checkedWorld().getSimulation().hasBodyFlag(id, Flag::CollideWithStatic);
}

void Body3D::setCollideWithStatic(bool value) {
    checkedWorld().changeSimulation().setBodyFlag(id, Flag::CollideWithStatic, value);
}

bool Body3D::hasEnhancedInternalEdgeRemoval() const {
    return checkedWorld().getSimulation().hasBodyFlag(id, Flag::EnhancedInternalEdgeRemoval);
}

void Body3D::setEnhancedInternalEdgeRemoval(bool value) {
    checkedWorld().changeSimulation().setBodyFlag(id, Flag::EnhancedInternalEdgeRemoval, value);
}

bool Body3D::isEnabled() const {
    return checkedWorld().getSimulation().hasBodyFlag(id, Flag::Enabled);
}

void Body3D::setEnabled(bool value) {
    checkedWorld().changeSimulation().setBodyFlag(id, Flag::Enabled, value);
}

Body3D::Events Body3D::getEvents() const {
    return checkedWorld().getSimulation().getBodyEvents(id);
}

void Body3D::setEvents(const Events& value) {
    checkedWorld().changeSimulation().setBodyEvents(id, value);
}

CollisionFilter3D Body3D::getFilter() const {
    return checkedWorld().getSimulation().getBodyFilter(id);
}

void Body3D::setFilter(const CollisionFilter3D& value) {
    checkedWorld().changeSimulation().setBodyFilter(id, value);
}

std::shared_ptr<const CollisionShape3D> Body3D::getShape() const {
    return checkedWorld().getSimulation().getBodyShape(id);
}

void Body3D::setShape(std::shared_ptr<const CollisionShape3D> value) {
    Simulation3D& simulation = checkedWorld().changeSimulation();
    requireOwnBody();
    requireShape(value, simulation.getBodyType(id), world->getBackendName());
    simulation.setBodyShape(id, value, std::nullopt);
}

void Body3D::setShape(std::shared_ptr<const CollisionShape3D> value, const math::Box3D& changed) {
    if (!changed.min.isFinite() || !changed.max.isFinite() || changed.isEmpty()) {
        throw std::invalid_argument("The box of what changed in the shape of a 3D body must have finite corners, the smallest at or below the largest on every axis.");
    }

    Simulation3D& simulation = checkedWorld().changeSimulation();
    requireOwnBody();
    requireShape(value, simulation.getBodyType(id), world->getBackendName());
    simulation.setBodyShape(id, value, changed);
}

math::Box3D Body3D::getBounds() const {
    return checkedWorld().getSimulation().getBodyBounds(id);
}

std::size_t Body3D::getChildCount() const {
    requireMutableCompound();
    return world->getSimulation().getChildCount(id);
}

std::size_t Body3D::addChild(const CollisionShape3D::Child& child) {
    requireMutableCompound();
    if (child.shape == nullptr) {
        throw std::invalid_argument("A child of a 3D body needs a shape.");
    }

    requireShape(child.shape, getType(), world->getBackendName());
    if (child.shape->getKind() == CollisionShape3D::Kind::Plane) {
        throw std::invalid_argument("A plane stands alone and is never the child of a mutable compound. Give the plane a body of its own.");
    }

    requireTransform({.position = child.position, .rotation = child.rotation});
    return world->changeSimulation().addChild(id, {.shape = child.shape, .position = child.position, .rotation = child.rotation.getNormalized()});
}

void Body3D::removeChild(std::size_t index) {
    requireMutableCompound();
    Simulation3D& simulation = world->changeSimulation();
    if (index >= simulation.getChildCount(id)) {
        throw std::out_of_range(std::format("The 3D body has no child at the index {}.", index));
    }

    if (simulation.getChildCount(id) == 1 && simulation.getBodyType(id) == Type::Dynamic) {
        throw std::logic_error("A dynamic 3D body keeps at least one child, since a body without a volume has no mass. Make the body static or kinematic first, or add another child before you remove this one.");
    }

    simulation.removeChild(id, index);
}

void Body3D::setChildTransform(std::size_t index, const Transform& value) {
    requireMutableCompound();
    requireTransform(value);
    Simulation3D& simulation = world->changeSimulation();
    if (index >= simulation.getChildCount(id)) {
        throw std::out_of_range(std::format("The 3D body has no child at the index {}.", index));
    }

    simulation.setChildTransform(id, index, {.position = value.position, .rotation = value.rotation.getNormalized()});
}

} // namespace haylen::physics3d
