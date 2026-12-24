#include "2d/physics/box2d/Converter2D.hpp"

#include <algorithm>
#include <bit>
#include <cmath>
#include <cstdint>

#include "haylen/math/Math.hpp"

namespace haylen::physics2d::box2d {

b2Vec2 Converter2D::toMeters(math::Vec2 value, float scale) noexcept {
    return {value.x / scale, value.y / scale};
}

math::Vec2 Converter2D::toPixels(b2Vec2 value, float scale) noexcept {
    return {value.x * scale, value.y * scale};
}

math::Rect2D Converter2D::toRect(b2AABB box, float scale) noexcept {
    return math::Rect2D::fromMinMax(toPixels(box.lowerBound, scale), toPixels(box.upperBound, scale));
}

std::uint64_t Converter2D::toBody(b2ShapeId shape) noexcept {
    return b2Shape_IsValid(shape) ? b2StoreBodyId(b2Shape_GetBody(shape)) : 0;
}

Converter2D::Contact Converter2D::toContact(b2ShapeId first, b2ShapeId second) noexcept {
    return {.first = toBody(first), .second = toBody(second), .firstShape = toChild(first), .secondShape = toChild(second)};
}

// Box2D keeps the points of a solved manifold relative to the center of mass of the first body, the relative normal velocity of each point from before the solve, negative while the shapes close in, and the impulses of the last sub-step.
void Converter2D::readManifold(Contact& contact, const b2Manifold& manifold, b2BodyId first, float scale) noexcept {
    contact.pointCount = static_cast<std::size_t>(std::clamp(manifold.pointCount, 0, static_cast<int>(contact.points.size())));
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

Converter2D::Contact Converter2D::toSolvedContact(b2ShapeId first, b2ShapeId second, b2ContactId contact, float scale) noexcept {
    Contact result = toContact(first, second);
    if (!b2Contact_IsValid(contact)) {
        return result;
    }

    const b2ContactData data = b2Contact_GetData(contact);
    readManifold(result, data.manifold, b2Shape_GetBody(data.shapeIdA), scale);
    return result;
}

b2BodyType Converter2D::toBodyType(Body2D::Type type) noexcept {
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

b2Filter Converter2D::toFilter(const CollisionFilter2D& filter) noexcept {
    b2Filter result = b2DefaultFilter();
    result.categoryBits = filter.category;
    result.maskBits = filter.mask | kQueryBit;
    result.groupIndex = filter.group;
    return result;
}

CollisionFilter2D Converter2D::toCollisionFilter(b2Filter filter) noexcept {
    return {.category = static_cast<std::uint32_t>(filter.categoryBits), .mask = static_cast<std::uint32_t>(filter.maskBits), .group = filter.groupIndex};
}

b2QueryFilter Converter2D::toQueryFilter(const CollisionFilter2D& filter) noexcept {
    return {.categoryBits = filter.category, .maskBits = filter.mask};
}

b2QueryFilter Converter2D::toQueryFilter(std::uint32_t mask) noexcept {
    return {.categoryBits = kQueryBit, .maskBits = mask};
}

b2SurfaceMaterial Converter2D::toSurfaceMaterial(const PhysicsMaterial2D& material, float scale) noexcept {
    b2SurfaceMaterial surface = b2DefaultSurfaceMaterial();
    surface.friction = material.friction;
    surface.restitution = material.restitution;
    surface.rollingResistance = material.rollingResistance;
    // Box2D moves bodies along the right perpendicular of the contact normal, which runs counter-clockwise on screen in the downward y of the engine, so the sign flips.
    surface.tangentSpeed = -material.tangentSpeed / scale;
    return surface;
}

b2ShapeDef Converter2D::toShapeDef(const PhysicsMaterial2D& material, const CollisionFilter2D& filter, bool sensor, const Body2D::Events& events, float scale) noexcept {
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
void* Converter2D::toUserData(std::optional<std::uint32_t> child) noexcept {
    const std::uintptr_t value = child ? std::uintptr_t{*child} + 1U : 0U;
    return std::bit_cast<void*>(value);
}

std::optional<std::uint32_t> Converter2D::toChild(b2ShapeId part) noexcept {
    if (!b2Shape_IsValid(part)) {
        return std::nullopt;
    }

    const auto value = std::bit_cast<std::uintptr_t>(b2Shape_GetUserData(part));
    return value == 0U ? std::nullopt : std::optional<std::uint32_t>(static_cast<std::uint32_t>(value - 1U));
}

std::vector<b2Vec2> Converter2D::toLocalPoints(std::span<const math::Vec2> points, math::Vec2 position, float rotation, float scale) {
    const float cosine = math::Math::cos(rotation);
    const float sine = math::Math::sin(rotation);
    std::vector<b2Vec2> result;
    result.reserve(points.size());
    for (const math::Vec2 point : points) {
        const math::Vec2 turned{point.x * cosine - point.y * sine, point.x * sine + point.y * cosine};
        result.push_back(toMeters(turned + position, scale));
    }

    return result;
}

} // namespace haylen::physics2d::box2d
