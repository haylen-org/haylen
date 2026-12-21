#include "haylen/2d/physics/Body2D.hpp"

#include <box2d/box2d.h>

#include <algorithm>
#include <cstddef>
#include <stdexcept>
#include <utility>

#include "2d/physics/BodyParts2D.hpp"
#include "2d/physics/Box2DConverter.hpp"
#include "haylen/2d/physics/ContactEvent2D.hpp"
#include "haylen/2d/physics/World2D.hpp"

namespace haylen::physics2d {

Body2D::Body2D(World2D* owner, std::uint64_t handle) noexcept : world(owner), worldHandle(owner != nullptr ? owner->handle : 0), id(handle) {}

std::uint64_t Body2D::checkedId() const {
    if (world != nullptr && !b2World_IsValid(b2LoadWorldId(worldHandle))) {
        throw std::logic_error("The physics world of the body was destroyed.");
    }

    if (!isValid()) {
        throw std::logic_error("The physics body was destroyed.");
    }

    return id;
}

bool Body2D::isValid() const noexcept {
    return world != nullptr && b2World_IsValid(b2LoadWorldId(worldHandle)) && b2Body_IsValid(b2LoadBodyId(id));
}

Body2D::Type Body2D::getType() const {
    switch (b2Body_GetType(b2LoadBodyId(checkedId()))) {
    case b2_staticBody:
        return Type::Static;
    case b2_kinematicBody:
        return Type::Kinematic;
    default:
        return Type::Dynamic;
    }
}

void Body2D::setType(Type value) {
    b2Body_SetType(b2LoadBodyId(checkedId()), Box2DConverter::toBodyType(value));
}

math::Vec2 Body2D::getPosition() const {
    const b2BodyId body = b2LoadBodyId(checkedId());
    return Box2DConverter::toPixels(b2Body_GetPosition(body), world->getPixelsPerMeter());
}

float Body2D::getRotation() const {
    return b2Rot_GetAngle(b2Body_GetRotation(b2LoadBodyId(checkedId())));
}

void Body2D::setTransform(math::Vec2 position, float rotation) {
    const b2BodyId body = b2LoadBodyId(checkedId());
    b2Body_SetTransform(body, Box2DConverter::toMeters(position, world->getPixelsPerMeter()), b2MakeRot(rotation));
}

void Body2D::moveTo(math::Vec2 position, float rotation, float seconds) {
    const b2BodyId body = b2LoadBodyId(checkedId());

    if (!std::isfinite(seconds) || seconds <= 0.0F) {
        throw std::invalid_argument("A physics body moves to a target over a positive time.");
    }

    // The velocities move the center of mass to where the target puts it, and a target the body already holds stops it.
    const b2Transform current = b2Body_GetTransform(body);
    const b2Transform target{Box2DConverter::toMeters(position, world->getPixelsPerMeter()), b2MakeRot(rotation)};
    const b2Vec2 center = b2Body_GetLocalCenter(body);
    b2Body_SetLinearVelocity(body, b2MulSV(1.0F / seconds, b2Sub(b2TransformPoint(target, center), b2TransformPoint(current, center))));

    if (!b2Body_GetMotionLocks(body).angularZ) {
        b2Body_SetAngularVelocity(body, b2RelativeAngle(current.q, target.q) / seconds);
    }
}

math::Vec2 Body2D::getVelocity() const {
    const b2BodyId body = b2LoadBodyId(checkedId());
    return Box2DConverter::toPixels(b2Body_GetLinearVelocity(body), world->getPixelsPerMeter());
}

void Body2D::setVelocity(math::Vec2 value) {
    const b2BodyId body = b2LoadBodyId(checkedId());
    b2Body_SetLinearVelocity(body, Box2DConverter::toMeters(value, world->getPixelsPerMeter()));
}

float Body2D::getAngularVelocity() const {
    return b2Body_GetAngularVelocity(b2LoadBodyId(checkedId()));
}

void Body2D::setAngularVelocity(float value) {
    b2Body_SetAngularVelocity(b2LoadBodyId(checkedId()), value);
}

math::Vec2 Body2D::getVelocityAt(math::Vec2 point) const {
    const float scale = world->getPixelsPerMeter();
    return Box2DConverter::toPixels(b2Body_GetWorldPointVelocity(b2LoadBodyId(checkedId()), Box2DConverter::toMeters(point, scale)), scale);
}

Body2D::MassData Body2D::getMassData() const {
    const b2MassData data = b2Body_GetMassData(b2LoadBodyId(checkedId()));
    const float scale = world->getPixelsPerMeter();
    return {.mass = data.mass, .center = Box2DConverter::toPixels(data.center, scale), .inertia = data.rotationalInertia * scale * scale};
}

void Body2D::setMassData(const MassData& value) {
    const b2BodyId body = b2LoadBodyId(checkedId());

    if (!std::isfinite(value.mass) || value.mass < 0.0F || !std::isfinite(value.inertia) || value.inertia < 0.0F || !std::isfinite(value.center.x) || !std::isfinite(value.center.y)) {
        throw std::invalid_argument("A physics body needs a finite mass, center of mass and inertia of zero or more.");
    }

    const float scale = world->getPixelsPerMeter();
    b2Body_SetMassData(body, {.mass = value.mass, .center = Box2DConverter::toMeters(value.center, scale), .rotationalInertia = value.inertia / (scale * scale)});
}

void Body2D::resetMassData() {
    b2Body_UpdateMassFromShapes(b2LoadBodyId(checkedId()));
}

float Body2D::getMass() const {
    return b2Body_GetMass(b2LoadBodyId(checkedId()));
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
    const b2BodyId body = b2LoadBodyId(checkedId());
    return Box2DConverter::toPixels(b2Body_GetWorldCenter(body), world->getPixelsPerMeter());
}

void Body2D::applyForce(math::Vec2 force, std::optional<math::Vec2> point, bool wake) {
    const float scale = world->getPixelsPerMeter();
    const b2BodyId body = b2LoadBodyId(checkedId());
    if (point) {
        b2Body_ApplyForce(body, Box2DConverter::toMeters(force, scale), Box2DConverter::toMeters(*point, scale), wake);
        return;
    }

    b2Body_ApplyForceToCenter(body, Box2DConverter::toMeters(force, scale), wake);
}

void Body2D::applyImpulse(math::Vec2 impulse, std::optional<math::Vec2> point) {
    const float scale = world->getPixelsPerMeter();
    const b2BodyId body = b2LoadBodyId(checkedId());
    if (point) {
        b2Body_ApplyLinearImpulse(body, Box2DConverter::toMeters(impulse, scale), Box2DConverter::toMeters(*point, scale), true);
        return;
    }

    b2Body_ApplyLinearImpulseToCenter(body, Box2DConverter::toMeters(impulse, scale), true);
}

void Body2D::applyTorque(float torque, bool wake) {
    const float scale = world->getPixelsPerMeter();
    b2Body_ApplyTorque(b2LoadBodyId(checkedId()), torque / (scale * scale), wake);
}

void Body2D::applyAngularImpulse(float impulse) {
    const float scale = world->getPixelsPerMeter();
    b2Body_ApplyAngularImpulse(b2LoadBodyId(checkedId()), impulse / (scale * scale), true);
}

float Body2D::getLinearDamping() const {
    return b2Body_GetLinearDamping(b2LoadBodyId(checkedId()));
}

void Body2D::setLinearDamping(float value) {
    b2Body_SetLinearDamping(b2LoadBodyId(checkedId()), Box2DConverter::toDamping(value));
}

float Body2D::getAngularDamping() const {
    return b2Body_GetAngularDamping(b2LoadBodyId(checkedId()));
}

void Body2D::setAngularDamping(float value) {
    b2Body_SetAngularDamping(b2LoadBodyId(checkedId()), Box2DConverter::toDamping(value));
}

float Body2D::getGravityScale() const {
    return b2Body_GetGravityScale(b2LoadBodyId(checkedId()));
}

void Body2D::setGravityScale(float value) {
    b2Body_SetGravityScale(b2LoadBodyId(checkedId()), value);
}

Body2D::MotionLocks Body2D::getMotionLocks() const {
    const b2MotionLocks locks = b2Body_GetMotionLocks(b2LoadBodyId(checkedId()));
    return {.x = locks.linearX, .y = locks.linearY, .rotation = locks.angularZ};
}

void Body2D::setMotionLocks(const MotionLocks& value) {
    b2Body_SetMotionLocks(b2LoadBodyId(checkedId()), {.linearX = value.x, .linearY = value.y, .angularZ = value.rotation});
}

bool Body2D::isBullet() const {
    return b2Body_IsBullet(b2LoadBodyId(checkedId()));
}

void Body2D::setBullet(bool value) {
    b2Body_SetBullet(b2LoadBodyId(checkedId()), value);
}

float Body2D::getContinuousThreshold() const {
    return b2Body_GetSafetyFactor(b2LoadBodyId(checkedId()));
}

void Body2D::setContinuousThreshold(float value) {
    b2Body_SetSafetyFactor(b2LoadBodyId(checkedId()), Box2DConverter::toContinuousThreshold(value));
}

bool Body2D::isSleepEnabled() const {
    return b2Body_IsSleepingEnabled(b2LoadBodyId(checkedId()));
}

void Body2D::setSleepEnabled(bool value) {
    b2Body_EnableSleeping(b2LoadBodyId(checkedId()), value);
}

float Body2D::getSleepThreshold() const {
    const b2BodyId body = b2LoadBodyId(checkedId());
    return b2Body_GetSleepThreshold(body) * world->getPixelsPerMeter();
}

void Body2D::setSleepThreshold(float value) {
    const b2BodyId body = b2LoadBodyId(checkedId());
    b2Body_SetSleepThreshold(body, Box2DConverter::toSpeed(value, world->getPixelsPerMeter()));
}

void Body2D::dropThrough(float seconds) {
    const std::uint64_t checked = checkedId();

    if (!std::isfinite(seconds) || seconds < 0.0F) {
        throw std::invalid_argument("A physics body drops through one-way platforms for a finite time of zero or more.");
    }

    world->droppingBodies[checked] = seconds;
    b2Body_SetAwake(b2LoadBodyId(checked), true);
}

bool Body2D::isAwake() const {
    return b2Body_IsAwake(b2LoadBodyId(checkedId()));
}

void Body2D::setAwake(bool value) {
    b2Body_SetAwake(b2LoadBodyId(checkedId()), value);
}

bool Body2D::isEnabled() const {
    return b2Body_IsEnabled(b2LoadBodyId(checkedId()));
}

void Body2D::setEnabled(bool value) {
    if (value) {
        b2Body_Enable(b2LoadBodyId(checkedId()));
        return;
    }

    b2Body_Disable(b2LoadBodyId(checkedId()));
}

std::shared_ptr<const CollisionShape2D> Body2D::getShape() const {
    return world->bodyShapes.at(checkedId()).shape;
}

void Body2D::setShape(std::shared_ptr<const CollisionShape2D> value) {
    World2D::BodyShape& record = world->bodyShapes.at(checkedId());
    if (value && record.sensor && value->getKind() == CollisionShape2D::Kind::Chain) {
        throw std::invalid_argument("A physics chain cannot be a sensor.");
    }

    // A shape that the world cannot build leaves the body with the shape it had.
    std::shared_ptr<const CollisionShape2D> previous = std::exchange(record.shape, std::move(value));
    try {
        BodyParts2D(*world, id).build();
    } catch (...) {
        record.shape = std::move(previous);
        BodyParts2D(*world, id).build();
        throw;
    }
}

CollisionShape2D::Compound Body2D::readCompound() const {
    const std::shared_ptr<const CollisionShape2D>& shape = world->bodyShapes.at(checkedId()).shape;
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

// The parts of the other children stay, so their contacts go on.
std::size_t Body2D::addChild(const CollisionShape2D::Child& child) {
    CollisionShape2D::Compound compound = readCompound();
    const std::size_t index = compound.children.size();
    compound.children.push_back(child);
    std::shared_ptr<const CollisionShape2D> shape = CollisionShape2D::make(std::move(compound));

    const auto part = static_cast<std::uint32_t>(index);
    BodyParts2D parts(*world, id);
    try {
        parts.buildChild(child, part);
    } catch (...) {
        parts.destroy(part);
        throw;
    }

    world->bodyShapes.at(id).shape = std::move(shape);
    b2Body_UpdateMassFromShapes(b2LoadBodyId(id));
    return index;
}

// The parts of the children after the removed one move down by one index, so their contacts go on.
void Body2D::removeChild(std::size_t index) {
    CollisionShape2D::Compound compound = readCompound();
    if (index >= compound.children.size()) {
        throw std::out_of_range("The physics body has no child at that index.");
    }

    compound.children.erase(compound.children.begin() + static_cast<std::ptrdiff_t>(index));
    BodyParts2D parts(*world, id);
    parts.destroy(static_cast<std::uint32_t>(index));
    parts.renumber(static_cast<std::uint32_t>(index));

    world->bodyShapes.at(id).shape = CollisionShape2D::make(std::move(compound));
    b2Body_UpdateMassFromShapes(b2LoadBodyId(id));
}

Material2D Body2D::getMaterial() const {
    return world->bodyShapes.at(checkedId()).material;
}

void Body2D::setMaterial(const Material2D& value) {
    value.validate();
    world->bodyShapes.at(checkedId()).material = value;
    BodyParts2D(*world, id).update();
}

CollisionFilter2D Body2D::getFilter() const {
    return world->bodyShapes.at(checkedId()).filter;
}

void Body2D::setFilter(const CollisionFilter2D& value) {
    world->bodyShapes.at(checkedId()).filter = value;
    BodyParts2D(*world, id).update();
}

bool Body2D::isSensor() const {
    return world->bodyShapes.at(checkedId()).sensor;
}

// Box2D makes a part a sensor only when it creates it, so the parts are built again.
void Body2D::setSensor(bool value) {
    World2D::BodyShape& record = world->bodyShapes.at(checkedId());
    if (record.sensor == value) {
        return;
    }

    if (value && record.shape && record.shape->getKind() == CollisionShape2D::Kind::Chain) {
        throw std::invalid_argument("A physics chain cannot be a sensor.");
    }

    record.sensor = value;
    try {
        BodyParts2D(*world, id).build();
    } catch (...) {
        record.sensor = !value;
        BodyParts2D(*world, id).build();
        throw;
    }
}

Body2D::Events Body2D::getEvents() const {
    return world->bodyShapes.at(checkedId()).events;
}

void Body2D::setEvents(const Events& value) {
    world->bodyShapes.at(checkedId()).events = value;
    BodyParts2D(*world, id).update();
}

std::vector<Body2D> Body2D::getOverlaps() const {
    std::vector<std::uint64_t> visitors;
    for (const b2ShapeId part : BodyParts2D::read(checkedId())) {
        if (!b2Shape_IsSensor(part)) {
            continue;
        }

        std::vector<b2ShapeId> found(static_cast<std::size_t>(b2Shape_GetSensorCapacity(part)));
        found.resize(static_cast<std::size_t>(b2Shape_GetSensorData(part, found.data(), static_cast<int>(found.size()))));
        for (const b2ShapeId visitor : found) {
            if (b2Shape_IsValid(visitor)) {
                visitors.push_back(b2StoreShapeId(visitor));
            }
        }
    }

    return world->toBodies(visitors);
}

math::Rect2D Body2D::getBounds() const {
    const b2AABB bounds = b2Body_ComputeBounds(b2LoadBodyId(checkedId()));
    const math::Vec2 min = Box2DConverter::toPixels(bounds.lowerBound, world->getPixelsPerMeter());
    const math::Vec2 max = Box2DConverter::toPixels(bounds.upperBound, world->getPixelsPerMeter());
    return {min.x, min.y, max.x - min.x, max.y - min.y};
}

std::vector<ContactEvent2D> Body2D::getContacts() const {
    const b2BodyId body = b2LoadBodyId(checkedId());
    std::vector<b2ContactData> data(static_cast<std::size_t>(b2Body_GetContactCapacity(body)));
    data.resize(static_cast<std::size_t>(b2Body_GetContactData(body, data.data(), static_cast<int>(data.size()))));

    const float scale = world->getPixelsPerMeter();
    std::vector<ContactEvent2D> contacts;
    for (const b2ContactData& contact : data) {
        if (contact.manifold.pointCount == 0) {
            continue;
        }

        // The manifold reads from the first shape toward the second, and the contact reads from the shape of this body.
        const bool first = B2_ID_EQUALS(b2Shape_GetBody(contact.shapeIdA), body);
        ContactEvent2D read = first ? Box2DConverter::toContact(world, contact.shapeIdA, contact.shapeIdB) : Box2DConverter::toContact(world, contact.shapeIdB, contact.shapeIdA);
        Box2DConverter::readManifold(read, contact.manifold, b2Shape_GetBody(contact.shapeIdA), scale);
        if (!first) {
            read.normal = -read.normal;
        }

        contacts.push_back(read);
    }

    return contacts;
}

std::vector<Body2D::Outline> Body2D::getOutlines() const {
    return BodyParts2D(*world, checkedId()).getOutlines();
}

Body2D Body2D::moveToWorld(World2D& target) {
    (void)checkedId();

    if (&target == world) {
        throw std::invalid_argument("A body moves only to another world.");
    }

    const World2D::BodyShape& record = world->bodyShapes.at(id);
    Body2D moved = target.addBody({.type = getType(), .shape = record.shape, .material = record.material, .filter = record.filter, .sensor = record.sensor, .events = record.events, .position = getPosition(), .rotation = getRotation(), .velocity = getVelocity(), .angularVelocity = getAngularVelocity(), .linearDamping = getLinearDamping(), .angularDamping = getAngularDamping(), .gravityScale = getGravityScale(), .locks = getMotionLocks(), .bullet = isBullet(), .continuousThreshold = getContinuousThreshold(), .fastRotation = world->fastBodies.contains(id), .sleepEnabled = isSleepEnabled(), .sleepThreshold = getSleepThreshold()});
    // The rotation goes over as the cosine and sine Box2D holds, since an angle read back and made into a rotation again drifts a little.
    b2Body_SetTransform(b2LoadBodyId(moved.getId()), Box2DConverter::toMeters(getPosition(), target.getPixelsPerMeter()), b2Body_GetRotation(b2LoadBodyId(id)));
    // A mass, center or inertia set by hand goes along, and the shape gives the same values otherwise.
    if (getType() == Type::Dynamic) {
        moved.setMassData(getMassData());
    }

    moved.setEnabled(isEnabled());
    moved.setAwake(isAwake());
    destroy();
    return moved;
}

void Body2D::destroy() {
    if (isValid()) {
        b2DestroyBody(b2LoadBodyId(id));
        world->forgetBody(id);
        world->countObjects();
    }
}

} // namespace haylen::physics2d
