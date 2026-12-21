#include "2d/physics/Box2DConverter.hpp"

#include <algorithm>
#include <bit>
#include <cmath>
#include <cstdint>
#include <stdexcept>

namespace haylen::physics2d {

b2Vec2 Box2DConverter::toMeters(math::Vec2 value, float scale) noexcept {
    return {value.x / scale, value.y / scale};
}

math::Vec2 Box2DConverter::toPixels(b2Vec2 value, float scale) noexcept {
    return {value.x * scale, value.y * scale};
}

ContactEvent2D Box2DConverter::toContact(World2D* world, b2ShapeId first, b2ShapeId second) {
    ContactEvent2D contact{.firstShape = toChild(first), .secondShape = toChild(second)};
    if (b2Shape_IsValid(first)) {
        contact.first = {world, b2StoreBodyId(b2Shape_GetBody(first))};
    }

    if (b2Shape_IsValid(second)) {
        contact.second = {world, b2StoreBodyId(b2Shape_GetBody(second))};
    }

    return contact;
}

SensorEvent2D Box2DConverter::toSensorEvent(World2D* world, b2ShapeId sensor, b2ShapeId visitor) {
    const ContactEvent2D pair = toContact(world, sensor, visitor);
    return {.sensor = pair.first, .visitor = pair.second, .sensorShape = pair.firstShape, .visitorShape = pair.secondShape};
}

// Box2D keeps the points of a solved manifold relative to the center of mass of the first body, the relative normal velocity of each point from before the solve, negative while the shapes close in, and the impulses of the last sub-step.
void Box2DConverter::readManifold(ContactEvent2D& contact, const b2Manifold& manifold, b2BodyId first, float scale) noexcept {
    contact.pointCount = static_cast<std::size_t>(std::clamp(manifold.pointCount, 0, static_cast<int>(ContactEvent2D::kMaxPoints)));
    contact.normal = {manifold.normal.x, manifold.normal.y};
    contact.speed = 0.0F;

    const b2Vec2 center = b2Body_GetWorldCenter(first);
    for (std::size_t index = 0; index < contact.pointCount; ++index) {
        const b2ManifoldPoint& source = manifold.points[index];
        ContactPoint2D& point = contact.points[index];
        point.point = toPixels(b2Add(center, source.anchorA), scale);
        point.separation = source.separation * scale;
        point.normalImpulse = source.normalImpulse * scale;
        point.tangentImpulse = source.tangentImpulse * scale;
        contact.speed = std::max(contact.speed, -source.normalVelocity * scale);
    }
}

ContactEvent2D Box2DConverter::toSolvedContact(World2D* world, b2ShapeId first, b2ShapeId second, b2ContactId contact, float scale) {
    ContactEvent2D result = toContact(world, first, second);
    if (!b2Contact_IsValid(contact)) {
        return result;
    }

    const b2ContactData data = b2Contact_GetData(contact);
    readManifold(result, data.manifold, b2Shape_GetBody(data.shapeIdA), scale);
    return result;
}

b2BodyType Box2DConverter::toBodyType(Body2D::Type type) noexcept {
    switch (type) {
    case Body2D::Type::Static:
        return b2_staticBody;
    case Body2D::Type::Kinematic:
        return b2_kinematicBody;
    case Body2D::Type::Dynamic:
        break;
    }

    return b2_dynamicBody;
}

b2Filter Box2DConverter::toFilter(const CollisionFilter2D& filter) noexcept {
    b2Filter result = b2DefaultFilter();
    result.categoryBits = filter.category;
    result.maskBits = filter.mask | kQueryBit;
    result.groupIndex = filter.group;
    return result;
}

CollisionFilter2D Box2DConverter::toCollisionFilter(b2Filter filter) noexcept {
    return {.category = static_cast<std::uint32_t>(filter.categoryBits), .mask = static_cast<std::uint32_t>(filter.maskBits), .group = filter.groupIndex};
}

b2QueryFilter Box2DConverter::toQueryFilter(const CollisionFilter2D& filter) noexcept {
    return {.categoryBits = filter.category, .maskBits = filter.mask};
}

b2QueryFilter Box2DConverter::toQueryFilter(std::uint32_t mask) noexcept {
    return {.categoryBits = kQueryBit, .maskBits = mask};
}

bool Box2DConverter::isFiniteAndNotNegative(float value) noexcept {
    return std::isfinite(value) && value >= 0.0F;
}

b2SurfaceMaterial Box2DConverter::toSurfaceMaterial(const Material2D& material, float scale) {
    material.validate();
    b2SurfaceMaterial surface = b2DefaultSurfaceMaterial();
    surface.friction = material.friction;
    surface.restitution = material.restitution;
    surface.rollingResistance = material.rollingResistance;
    // Box2D moves bodies along the right perpendicular of the contact normal, which runs counter-clockwise on screen in the downward y of the engine, so the sign flips.
    surface.tangentSpeed = -material.tangentSpeed / scale;
    return surface;
}

b2ShapeDef Box2DConverter::toShapeDef(const Material2D& material, const CollisionFilter2D& filter, bool sensor, const Body2D::Events& events, float scale) {
    b2ShapeDef def = b2DefaultShapeDef();
    def.material = toSurfaceMaterial(material, scale);
    def.density = material.density;
    def.filter = toFilter(filter);
    def.isSensor = sensor;
    def.enableSensorEvents = events.sensor;
    def.enableContactEvents = events.contact;
    def.enableHitEvents = events.hit;
    return def;
}

// Box2D keeps one pointer for each part, which holds the index of its child plus one, so a part of a shape that is no compound holds nothing.
void* Box2DConverter::toUserData(std::optional<std::uint32_t> child) noexcept {
    const std::uintptr_t value = child ? std::uintptr_t{*child} + 1U : 0U;
    return std::bit_cast<void*>(value);
}

std::optional<std::uint32_t> Box2DConverter::toChild(b2ShapeId part) noexcept {
    if (!b2Shape_IsValid(part)) {
        return std::nullopt;
    }

    const auto value = std::bit_cast<std::uintptr_t>(b2Shape_GetUserData(part));
    return value == 0U ? std::nullopt : std::optional<std::uint32_t>(static_cast<std::uint32_t>(value - 1U));
}

float Box2DConverter::toDamping(float value) {
    if (!isFiniteAndNotNegative(value)) {
        throw std::invalid_argument("A physics body needs a finite damping of zero or more.");
    }

    return value;
}

float Box2DConverter::toContinuousThreshold(float value) {
    if (!isFiniteAndNotNegative(value)) {
        throw std::invalid_argument("A physics body needs a finite continuous threshold of zero or more.");
    }

    return value;
}

float Box2DConverter::toSpeed(float value, float scale) {
    if (!isFiniteAndNotNegative(value)) {
        throw std::invalid_argument("A physics speed needs to be finite and zero or more.");
    }

    return value / scale;
}

float Box2DConverter::toPositive(float value, const char* message) {
    if (!std::isfinite(value) || value <= 0.0F) {
        throw std::invalid_argument(message);
    }

    return value;
}

std::vector<b2Vec2> Box2DConverter::toLocalPoints(std::span<const math::Vec2> points, math::Vec2 position, float rotation, float scale) {
    const float cosine = std::cos(rotation);
    const float sine = std::sin(rotation);
    std::vector<b2Vec2> result;
    result.reserve(points.size());
    for (const math::Vec2 point : points) {
        const math::Vec2 turned{point.x * cosine - point.y * sine, point.x * sine + point.y * cosine};
        result.push_back(toMeters(turned + position, scale));
    }

    return result;
}

} // namespace haylen::physics2d
