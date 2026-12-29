#include "haylen/2d/physics/Body2D.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <span>
#include <stdexcept>
#include <utility>
#include <variant>

#include "2d/physics/ValueValidator2D.hpp"
#include "2d/physics/WorldSlots2D.hpp"
#include "haylen/2d/physics/ContactEvent2D.hpp"
#include "haylen/2d/physics/PhysicsWorld2D.hpp"

namespace haylen::physics2d {

const Body2D::PushOptions Body2D::kDefaultPush{};

Body2D::Body2D(PhysicsWorld2D* owner, std::uint64_t handle) noexcept : world(owner), worldKey(owner != nullptr ? owner->key : 0), id(handle) {}

void Body2D::describe(core::TypeBuilder<Body2D>& type) {
    const core::TypeDescriptor::Flags kept{.serialize = true, .inspect = true};
    const core::TypeDescriptor::Flags moving{.serialize = true, .animate = true, .inspect = true};
    const core::TypeDescriptor::Flags shown{.inspect = true};
    type.name("Body2D");
    type.validity<&Body2D::isValid>();
    type.property<&Body2D::getType, &Body2D::setType>("type", {.flags = kept});
    type.property<&Body2D::getPosition, &Body2D::setPosition>("position", {.flags = moving});
    type.property<&Body2D::getRotation, &Body2D::setRotation>("rotation", {.flags = moving, .unit = "radians"});
    type.property<&Body2D::getLinearVelocity, &Body2D::setLinearVelocity>("linearVelocity", {.flags = moving});
    type.property<&Body2D::getAngularVelocity, &Body2D::setAngularVelocity>("angularVelocity", {.flags = moving, .unit = "radians per second"});
    type.property<&Body2D::getMass, &Body2D::setMass>("mass", {.flags = moving, .unit = "kilograms"});
    type.property<&Body2D::getInertia, &Body2D::setInertia>("inertia", {.flags = kept});
    type.property<&Body2D::getCenterOfMass, &Body2D::setCenterOfMass>("centerOfMass", {.flags = kept});
    type.property<&Body2D::getWorldCenter>("worldCenter", {.flags = shown});
    type.property<&Body2D::getLinearDamping, &Body2D::setLinearDamping>("linearDamping", {.flags = moving});
    type.property<&Body2D::getAngularDamping, &Body2D::setAngularDamping>("angularDamping", {.flags = moving});
    type.property<&Body2D::getGravityScale, &Body2D::setGravityScale>("gravityScale", {.flags = moving});
    type.property<&Body2D::isBullet, &Body2D::setBullet>("bullet", {.flags = kept});
    type.property<&Body2D::getContinuousThreshold, &Body2D::setContinuousThreshold>("continuousThreshold", {.flags = kept});
    type.property<&Body2D::isSleepEnabled, &Body2D::setSleepEnabled>("sleepEnabled", {.flags = kept});
    type.property<&Body2D::getSleepVelocity, &Body2D::setSleepVelocity>("sleepVelocity", {.flags = kept});
    type.property<&Body2D::isAwake, &Body2D::setAwake>("awake", {.flags = shown});
    type.property<&Body2D::isSensor, &Body2D::setSensor>("sensor", {.flags = kept});
    type.property<&Body2D::isEnabled, &Body2D::setEnabled>("enabled", {.flags = kept});
    type.method<&Body2D::getVelocityAt>("velocityAt");
}

PhysicsWorld2D& Body2D::checkedWorld() const {
    if (world != nullptr && !WorldSlots2D::isLive(worldKey)) {
        throw std::logic_error("The physics world of the body was destroyed.");
    }

    if (!isValid()) {
        throw std::logic_error("The physics body was destroyed.");
    }

    return *world;
}

bool Body2D::isValid() const noexcept {
    return world != nullptr && WorldSlots2D::isLive(worldKey) && world->simulation->isBodyValid(id);
}

Body2D::Type Body2D::getType() const {
    return checkedWorld().getSimulation().getBodyType(id);
}

void Body2D::setType(Type value) {
    checkedWorld().changeSimulation().setBodyType(id, value);
}

math::Vec2 Body2D::getPosition() const {
    return checkedWorld().getSimulation().getBodyTransform(id).position;
}

float Body2D::getRotation() const {
    return checkedWorld().getSimulation().getBodyTransform(id).rotation;
}

void Body2D::setTransform(math::Vec2 position, float rotation) {
    PhysicsWorld2D& owner = checkedWorld();
    Simulation2D& simulation = owner.changeSimulation();
    simulation.setBodyTransform(id, ValueValidator2D::checkTransform({.position = position, .rotation = rotation}));
    owner.restartMotion(id);
}

void Body2D::setPosition(math::Vec2 value) {
    setTransform(value, getRotation());
}

void Body2D::setRotation(float value) {
    setTransform(getPosition(), value);
}

void Body2D::moveTo(math::Vec2 position, float rotation, float seconds) {
    Simulation2D& simulation = checkedWorld().changeSimulation();
    if (!std::isfinite(seconds) || seconds <= 0.0F) {
        throw std::invalid_argument("A physics body moves to a target over a positive time.");
    }

    simulation.moveBody(id, ValueValidator2D::checkTransform({.position = position, .rotation = rotation}), seconds);
}

math::Vec2 Body2D::getLinearVelocity() const {
    return checkedWorld().getSimulation().getBodyVector(id, Simulation2D::BodyVector::LinearVelocity);
}

void Body2D::setLinearVelocity(math::Vec2 value) {
    Simulation2D& simulation = checkedWorld().changeSimulation();
    simulation.setBodyLinearVelocity(id, ValueValidator2D::checkBody("linear velocity", value));
}

float Body2D::getAngularVelocity() const {
    return checkedWorld().getSimulation().getBodyValue(id, Simulation2D::BodyValue::AngularVelocity);
}

void Body2D::setAngularVelocity(float value) {
    Simulation2D& simulation = checkedWorld().changeSimulation();
    simulation.setBodyValue(id, Simulation2D::BodyValue::AngularVelocity, ValueValidator2D::checkBody("angular velocity", value));
}

math::Vec2 Body2D::getVelocityAt(math::Vec2 point) const {
    return checkedWorld().getSimulation().getVelocityAt(id, point);
}

Body2D::MassData Body2D::getMassData() const {
    return checkedWorld().getSimulation().getMassData(id);
}

void Body2D::setMassData(const MassData& value) {
    Simulation2D& simulation = checkedWorld().changeSimulation();
    if (!std::isfinite(value.mass) || value.mass < 0.0F || !std::isfinite(value.inertia) || value.inertia < 0.0F || !std::isfinite(value.center.x) || !std::isfinite(value.center.y)) {
        throw std::invalid_argument("A physics body needs a finite mass, center of mass and inertia of zero or more.");
    }

    simulation.setMassData(id, value);
}

void Body2D::resetMass() {
    checkedWorld().changeSimulation().resetMass(id);
}

float Body2D::getMass() const {
    return getMassData().mass;
}

void Body2D::setMass(float value) {
    MassData data = getMassData();
    data.inertia = data.mass > 0.0F ? data.inertia * value / data.mass : data.inertia;
    data.mass = value;
    setMassData(data);
}

math::Vec2 Body2D::getCenterOfMass() const {
    return getMassData().center;
}

void Body2D::setCenterOfMass(math::Vec2 value) {
    MassData data = getMassData();
    data.center = value;
    setMassData(data);
}

float Body2D::getInertia() const {
    return getMassData().inertia;
}

void Body2D::setInertia(float value) {
    MassData data = getMassData();
    data.inertia = value;
    setMassData(data);
}

math::Vec2 Body2D::getWorldCenter() const {
    return checkedWorld().getSimulation().getBodyVector(id, Simulation2D::BodyVector::WorldCenter);
}

void Body2D::applyForce(math::Vec2 force, std::optional<math::Vec2> point, const PushOptions& options) {
    Simulation2D& simulation = checkedWorld().changeSimulation();
    ValueValidator2D::checkPush("force", force, point);
    simulation.pushBody(id, Simulation2D::Push::Force, force, point, options.wake);
}

void Body2D::applyImpulse(math::Vec2 impulse, std::optional<math::Vec2> point) {
    Simulation2D& simulation = checkedWorld().changeSimulation();
    ValueValidator2D::checkPush("impulse", impulse, point);
    simulation.pushBody(id, Simulation2D::Push::Impulse, impulse, point, true);
}

void Body2D::applyTorque(float torque, const PushOptions& options) {
    Simulation2D& simulation = checkedWorld().changeSimulation();
    simulation.turnBody(id, Simulation2D::Push::Force, ValueValidator2D::checkBody("torque", torque), options.wake);
}

void Body2D::applyAngularImpulse(float impulse) {
    Simulation2D& simulation = checkedWorld().changeSimulation();
    simulation.turnBody(id, Simulation2D::Push::Impulse, ValueValidator2D::checkBody("angular impulse", impulse), true);
}

float Body2D::getLinearDamping() const {
    return checkedWorld().getSimulation().getBodyValue(id, Simulation2D::BodyValue::LinearDamping);
}

void Body2D::setLinearDamping(float value) {
    Simulation2D& simulation = checkedWorld().changeSimulation();
    simulation.setBodyValue(id, Simulation2D::BodyValue::LinearDamping, ValueValidator2D::checkDamping(value));
}

float Body2D::getAngularDamping() const {
    return checkedWorld().getSimulation().getBodyValue(id, Simulation2D::BodyValue::AngularDamping);
}

void Body2D::setAngularDamping(float value) {
    Simulation2D& simulation = checkedWorld().changeSimulation();
    simulation.setBodyValue(id, Simulation2D::BodyValue::AngularDamping, ValueValidator2D::checkDamping(value));
}

float Body2D::getGravityScale() const {
    return checkedWorld().getSimulation().getBodyValue(id, Simulation2D::BodyValue::GravityScale);
}

void Body2D::setGravityScale(float value) {
    Simulation2D& simulation = checkedWorld().changeSimulation();
    simulation.setBodyValue(id, Simulation2D::BodyValue::GravityScale, ValueValidator2D::checkBody("gravity scale", value));
}

Body2D::MotionLocks Body2D::getMotionLocks() const {
    return checkedWorld().getSimulation().getMotionLocks(id);
}

void Body2D::setMotionLocks(const MotionLocks& value) {
    checkedWorld().changeSimulation().setMotionLocks(id, value);
}

bool Body2D::isBullet() const {
    return checkedWorld().getSimulation().hasBodyFlag(id, Simulation2D::BodyFlag::Bullet);
}

void Body2D::setBullet(bool value) {
    checkedWorld().changeSimulation().setBodyFlag(id, Simulation2D::BodyFlag::Bullet, value);
}

float Body2D::getContinuousThreshold() const {
    return checkedWorld().getSimulation().getBodyValue(id, Simulation2D::BodyValue::ContinuousThreshold);
}

void Body2D::setContinuousThreshold(float value) {
    Simulation2D& simulation = checkedWorld().changeSimulation();
    simulation.setBodyValue(id, Simulation2D::BodyValue::ContinuousThreshold, ValueValidator2D::checkContinuousThreshold(value));
}

bool Body2D::isSleepEnabled() const {
    return checkedWorld().getSimulation().hasBodyFlag(id, Simulation2D::BodyFlag::SleepEnabled);
}

void Body2D::setSleepEnabled(bool value) {
    checkedWorld().changeSimulation().setBodyFlag(id, Simulation2D::BodyFlag::SleepEnabled, value);
}

float Body2D::getSleepVelocity() const {
    return checkedWorld().getSimulation().getBodyValue(id, Simulation2D::BodyValue::SleepVelocity);
}

void Body2D::setSleepVelocity(float value) {
    Simulation2D& simulation = checkedWorld().changeSimulation();
    simulation.setBodyValue(id, Simulation2D::BodyValue::SleepVelocity, ValueValidator2D::checkSpeed(value));
}

void Body2D::dropThrough(float seconds) {
    Simulation2D& simulation = checkedWorld().changeSimulation();
    if (!std::isfinite(seconds) || seconds < 0.0F) {
        throw std::invalid_argument("A physics body drops through one-way platforms for a finite time of zero or more.");
    }

    simulation.setDroppingThrough(id, seconds);
}

bool Body2D::isAwake() const {
    return checkedWorld().getSimulation().hasBodyFlag(id, Simulation2D::BodyFlag::Awake);
}

void Body2D::setAwake(bool value) {
    checkedWorld().changeSimulation().setBodyFlag(id, Simulation2D::BodyFlag::Awake, value);
}

bool Body2D::isEnabled() const {
    return checkedWorld().getSimulation().hasBodyFlag(id, Simulation2D::BodyFlag::Enabled);
}

void Body2D::setEnabled(bool value) {
    checkedWorld().changeSimulation().setBodyFlag(id, Simulation2D::BodyFlag::Enabled, value);
}

std::shared_ptr<const CollisionShape2D> Body2D::getShape() const {
    return checkedWorld().getSimulation().getBodyShape(id).shape;
}

void Body2D::setShape(std::shared_ptr<const CollisionShape2D> value) {
    Simulation2D& simulation = checkedWorld().changeSimulation();
    Simulation2D::BodyShape changed = simulation.getBodyShape(id);
    ValueValidator2D::checkSensorChains(value.get(), changed.sensor);
    changed.shape = std::move(value);
    simulation.setBodyShape(id, changed);
}

CollisionShape2D::Compound Body2D::readCompound() const {
    const std::shared_ptr<const CollisionShape2D>& shape = checkedWorld().getSimulation().getBodyShape(id).shape;
    if (!shape) {
        return {};
    }

    if (shape->getKind() != CollisionShape2D::Kind::Compound) {
        throw std::logic_error("Only a body whose shape is a compound, or that has no shape, takes children.");
    }

    return std::get<CollisionShape2D::Compound>(shape->getGeometry());
}

std::size_t Body2D::getChildCount() const {
    return readCompound().children.size();
}

std::size_t Body2D::addChild(const CollisionShape2D::Child& child) {
    return changeChildren({}, std::span(&child, 1));
}

void Body2D::removeChild(std::size_t index) {
    if (index >= readCompound().children.size()) {
        throw std::out_of_range("The physics body has no child at that index.");
    }

    const auto removed = static_cast<std::uint32_t>(index);
    static_cast<void>(changeChildren(std::span(&removed, 1), {}));
}

// The parts of the children that stay keep their contacts.
std::size_t Body2D::changeChildren(std::span<const std::uint32_t> removed, std::span<const CollisionShape2D::Child> added) {
    CollisionShape2D::Compound held = readCompound();
    if (!removed.empty() && (removed.back() >= held.children.size() || std::ranges::adjacent_find(removed, std::greater_equal{}) != removed.end())) {
        throw std::out_of_range("The children to take out of a physics body are indices of its children, each once.");
    }

    CollisionShape2D::Compound compound;
    compound.children.reserve(held.children.size() - removed.size() + added.size());
    auto next = removed.begin();
    for (std::size_t index = 0; index < held.children.size(); ++index) {
        if (next != removed.end() && *next == index) {
            ++next;
        } else {
            compound.children.push_back(std::move(held.children[index]));
        }
    }

    const std::size_t first = compound.children.size();
    compound.children.insert(compound.children.end(), added.begin(), added.end());
    const std::shared_ptr<const CollisionShape2D> shape = CollisionShape2D::make(std::move(compound));

    Simulation2D& simulation = world->changeSimulation();
    ValueValidator2D::checkSensorChains(shape.get(), simulation.getBodyShape(id).sensor);
    simulation.changeChildren(id, shape, removed, added.size());
    return first;
}

PhysicsMaterial2D Body2D::getMaterial() const {
    return checkedWorld().getSimulation().getBodyShape(id).material;
}

void Body2D::setMaterial(const PhysicsMaterial2D& value) {
    Simulation2D& simulation = checkedWorld().changeSimulation();
    value.validate();
    Simulation2D::BodyShape changed = simulation.getBodyShape(id);
    changed.material = value;
    simulation.setBodyShape(id, changed);
}

CollisionFilter2D Body2D::getFilter() const {
    return checkedWorld().getSimulation().getBodyShape(id).filter;
}

void Body2D::setFilter(const CollisionFilter2D& value) {
    Simulation2D& simulation = checkedWorld().changeSimulation();
    Simulation2D::BodyShape changed = simulation.getBodyShape(id);
    changed.filter = value;
    simulation.setBodyShape(id, changed);
}

bool Body2D::isSensor() const {
    return checkedWorld().getSimulation().getBodyShape(id).sensor;
}

void Body2D::setSensor(bool value) {
    Simulation2D& simulation = checkedWorld().changeSimulation();
    Simulation2D::BodyShape changed = simulation.getBodyShape(id);
    if (changed.sensor == value) {
        return;
    }

    ValueValidator2D::checkSensorChains(changed.shape.get(), value);
    changed.sensor = value;
    simulation.setBodyShape(id, changed);
}

Body2D::Events Body2D::getEvents() const {
    return checkedWorld().getSimulation().getBodyShape(id).events;
}

void Body2D::setEvents(const Events& value) {
    Simulation2D& simulation = checkedWorld().changeSimulation();
    Simulation2D::BodyShape changed = simulation.getBodyShape(id);
    changed.events = value;
    simulation.setBodyShape(id, changed);
}

std::vector<Body2D> Body2D::getOverlaps() const {
    PhysicsWorld2D& owner = checkedWorld();
    std::vector<Simulation2D::BodyId> visitors;
    owner.getSimulation().collectOverlaps(id, visitors);

    std::vector<Body2D> bodies;
    bodies.reserve(visitors.size());
    for (const Simulation2D::BodyId visitor : visitors) {
        bodies.emplace_back(&owner, visitor);
    }

    return bodies;
}

math::Rect2D Body2D::getBounds() const {
    return checkedWorld().getSimulation().getBodyBounds(id);
}

std::vector<ContactEvent2D> Body2D::getContacts() const {
    const PhysicsWorld2D& owner = checkedWorld();
    std::vector<Simulation2D::Contact> read;
    owner.getSimulation().readBodyContacts(id, read);

    std::vector<ContactEvent2D> contacts;
    contacts.reserve(read.size());
    for (const Simulation2D::Contact& contact : read) {
        contacts.push_back(owner.toContactEvent(contact));
    }

    return contacts;
}

std::vector<Body2D::Outline> Body2D::getOutlines() const {
    return checkedWorld().getSimulation().getBodyOutlines(id);
}

Body2D Body2D::moveToWorld(PhysicsWorld2D& target) {
    const Simulation2D& simulation = checkedWorld().getSimulation();
    if (&target == world) {
        throw std::invalid_argument("A body moves only to another world.");
    }

    const Simulation2D::BodyShape& record = simulation.getBodyShape(id);
    const Type type = getType();
    Body2D moved = target.addBody({.type = type, .shape = record.shape, .material = record.material, .filter = record.filter, .sensor = record.sensor, .events = record.events, .position = getPosition(), .rotation = getRotation(), .linearVelocity = getLinearVelocity(), .angularVelocity = getAngularVelocity(), .linearDamping = getLinearDamping(), .angularDamping = getAngularDamping(), .gravityScale = getGravityScale(), .locks = getMotionLocks(), .bullet = isBullet(), .continuousThreshold = getContinuousThreshold(), .fastRotation = simulation.hasFastRotation(id), .sleepEnabled = isSleepEnabled(), .sleepVelocity = getSleepVelocity()});

    // A mass, center or inertia set by hand goes along, and the shape gives the same values otherwise, which a backend that takes no other mass needs no call for.
    const MassData mass = getMassData();
    if (type == Type::Dynamic && (target.getCapabilities().massSettings || mass != moved.getMassData())) {
        moved.setMassData(mass);
    }

    moved.setEnabled(isEnabled());
    moved.setAwake(isAwake());
    destroy();
    return moved;
}

void Body2D::destroy() {
    if (!isValid()) {
        return;
    }

    world->changeSimulation().removeBody(id);
    world->forgetBody(id);
    world->countObjects();
}

} // namespace haylen::physics2d
