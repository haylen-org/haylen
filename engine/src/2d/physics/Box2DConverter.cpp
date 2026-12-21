#include "2d/physics/Box2DConverter.hpp"

#include <algorithm>
#include <cmath>
#include <stdexcept>

namespace haylen::physics2d {

b2Vec2 Box2DConverter::toMeters(math::Vec2 value, float scale) noexcept {
    return {value.x / scale, value.y / scale};
}

math::Vec2 Box2DConverter::toPixels(b2Vec2 value, float scale) noexcept {
    return {value.x * scale, value.y * scale};
}

ContactEvent2D Box2DConverter::toContact(World2D* world, b2ShapeId first, b2ShapeId second) {
    ContactEvent2D contact{.firstShape = {world, b2StoreShapeId(first)}, .secondShape = {world, b2StoreShapeId(second)}};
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
    result.maskBits = filter.mask;
    result.groupIndex = filter.group;
    return result;
}

b2QueryFilter Box2DConverter::toQueryFilter(const CollisionFilter2D& filter) noexcept {
    return {.categoryBits = filter.category, .maskBits = filter.mask};
}

bool Box2DConverter::collides(const CollisionFilter2D& filter, b2Filter shape) noexcept {
    if (filter.group != 0 && filter.group == shape.groupIndex) {
        return filter.group > 0;
    }

    return (filter.mask & shape.categoryBits) != 0 && (filter.category & shape.maskBits) != 0;
}

bool Box2DConverter::isFiniteAndNotNegative(float value) noexcept {
    return std::isfinite(value) && value >= 0.0F;
}

void Box2DConverter::checkShapeOptions(const Shape::Options& options) {
    if (!isFiniteAndNotNegative(options.density) || !isFiniteAndNotNegative(options.friction) || !isFiniteAndNotNegative(options.restitution) || !isFiniteAndNotNegative(options.rollingResistance)) {
        throw std::invalid_argument("A physics shape needs a finite density, friction, restitution and rolling resistance of zero or more.");
    }

    if (options.oneWay && options.oneWay->isZero()) {
        throw std::invalid_argument("A one-way direction cannot be zero.");
    }
}

b2SurfaceMaterial Box2DConverter::toSurfaceMaterial(const Shape::Options& options) {
    checkShapeOptions(options);
    b2SurfaceMaterial material = b2DefaultSurfaceMaterial();
    material.friction = options.friction;
    material.restitution = options.restitution;
    material.rollingResistance = options.rollingResistance;
    return material;
}

b2ShapeDef Box2DConverter::toShapeDef(const Shape::Options& options) {
    b2ShapeDef def = b2DefaultShapeDef();
    def.material = toSurfaceMaterial(options);
    def.density = options.density;
    def.filter = toFilter(options.filter);
    def.isSensor = options.sensor;
    def.enableSensorEvents = options.sensorEvents;
    def.enableContactEvents = options.contactEvents;
    def.enableHitEvents = options.hitEvents;
    return def;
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

std::vector<b2Vec2> Box2DConverter::toLocalPoints(std::span<const math::Vec2> points, const Shape::Options& options, float scale) {
    const float cosine = std::cos(options.rotation);
    const float sine = std::sin(options.rotation);
    std::vector<b2Vec2> result;
    result.reserve(points.size());
    for (const math::Vec2 point : points) {
        const math::Vec2 turned{point.x * cosine - point.y * sine, point.x * sine + point.y * cosine};
        result.push_back(toMeters(turned + options.offset, scale));
    }

    return result;
}

b2Polygon Box2DConverter::toHullPolygon(std::span<const b2Vec2> points) {
    const b2Hull hull = b2ComputeHull(points.data(), static_cast<int>(points.size()));
    if (hull.count == 0) {
        throw std::invalid_argument("A physics polygon needs at least three points that are not on one line.");
    }

    return b2MakePolygon(&hull, 0.0F);
}

} // namespace haylen::physics2d
