#include "2d/physics/box2d/ContactFilter2D.hpp"

#include <algorithm>
#include <cstddef>

#include "2d/physics/box2d/Converter2D.hpp"
#include "2d/physics/box2d/Simulation2D.hpp"
#include "haylen/2d/physics/ContactListener2D.hpp"
#include "haylen/platform/BoundaryGuard.hpp"

namespace haylen::physics2d::box2d {

// The manifold normal points from the first shape to the second, and a contact that does not hold loses its points.
void ContactFilter2D::preSolve(b2ShapeId shapeA, b2ShapeId shapeB, b2Manifold* manifold, b2ContactMaterial* material, void* context) {
    // clang-format off
    platform::BoundaryGuard::runRealtime(__func__, [&] {
        const auto& simulation = *static_cast<const Simulation2D*>(context);
        const math::Vec2 normal{manifold->normal.x, manifold->normal.y};
        const Touch touch = deepest(shapeA, *manifold);
        if (!holds(simulation, shapeA, shapeB, normal, touch) || !holds(simulation, shapeB, shapeA, -normal, touch)) {
            manifold->pointCount = 0;
            return;
        }

        if (simulation.getContactHandler() != nullptr && !listen(simulation, shapeA, shapeB, *manifold, *material)) {
            manifold->pointCount = 0;
        }
    });
    // clang-format on
}

// A fast body reaches the surface it hits, so it stands on a platform it falls on from the open side, and passes a body that the handler refuses.
bool ContactFilter2D::preContinuous(b2ShapeId shapeA, b2ShapeId shapeB, b2Pos point, b2Vec2 normal, void* context) {
    // clang-format off
    return platform::BoundaryGuard::runRealtime(__func__, true, [&]() -> bool {
        const auto& simulation = *static_cast<const Simulation2D*>(context);
        const Touch touch{.point = point, .separation = 0.0F};
        if (!holds(simulation, shapeA, shapeB, {normal.x, normal.y}, touch) || !holds(simulation, shapeB, shapeA, {-normal.x, -normal.y}, touch)) {
            return false;
        }

        return simulation.getContactHandler() == nullptr || validate(simulation, shapeA, shapeB);
    });
    // clang-format on
}

void ContactFilter2D::collectStanding(const Simulation2D& simulation) {
    standing.clear();
    bodies.clear();
    for (const auto& [shape, platform] : simulation.getOneWayShapes()) {
        const std::uint64_t body = b2StoreBodyId(b2Shape_GetBody(b2LoadShapeId(shape)));
        if (std::find(bodies.begin(), bodies.end(), body) == bodies.end()) {
            bodies.push_back(body);
        }
    }

    for (const std::uint64_t body : bodies) {
        const b2BodyId id = b2LoadBodyId(body);
        contacts.resize(static_cast<std::size_t>(b2Body_GetContactCapacity(id)));
        const int count = b2Body_GetContactData(id, contacts.data(), static_cast<int>(contacts.size()));
        for (int index = 0; index < count; ++index) {
            const std::uint64_t first = b2StoreShapeId(contacts[static_cast<std::size_t>(index)].shapeIdA);
            const std::uint64_t second = b2StoreShapeId(contacts[static_cast<std::size_t>(index)].shapeIdB);
            if (simulation.getOneWayShapes().contains(first)) {
                standing.emplace_back(first, second);
            }

            if (simulation.getOneWayShapes().contains(second)) {
                standing.emplace_back(second, first);
            }
        }
    }

    std::sort(standing.begin(), standing.end());
    standing.erase(std::unique(standing.begin(), standing.end()), standing.end());
}

bool ContactFilter2D::validate(const Simulation2D& simulation, b2ShapeId shapeA, b2ShapeId shapeB) {
    return simulation.getContactHandler()->validate(b2StoreBodyId(b2Shape_GetBody(shapeA)), b2StoreBodyId(b2Shape_GetBody(shapeB)));
}

// Asks the handler whether a contact holds and lets it change its material, with its points in world units measured from the origin of the first body, as Box2D keeps them before it solves the contact, and the speed at which the bodies close in at its deepest point.
bool ContactFilter2D::listen(const Simulation2D& simulation, b2ShapeId shapeA, b2ShapeId shapeB, const b2Manifold& manifold, b2ContactMaterial& material) {
    if (!validate(simulation, shapeA, shapeB)) {
        return false;
    }

    const float scale = simulation.getScale();
    Converter2D::Contact contact = Converter2D::toContact(shapeA, shapeB);
    contact.normal = {manifold.normal.x, manifold.normal.y};
    contact.pointCount = static_cast<std::size_t>(std::clamp(manifold.pointCount, 0, static_cast<int>(contact.points.size())));
    const b2BodyId firstBody = b2Shape_GetBody(shapeA);
    const b2Vec2 origin = b2Body_GetPosition(firstBody);
    for (std::size_t index = 0; index < contact.pointCount; ++index) {
        const b2ManifoldPoint& source = manifold.points[index];
        contact.points[index] = {.point = Converter2D::toPixels(b2Add(origin, source.anchorA), scale), .separation = source.separation * scale};
    }

    const Touch touch = deepest(shapeA, manifold);
    const b2Vec2 relative = b2Sub(b2Body_GetWorldPointVelocity(b2Shape_GetBody(shapeB), touch.point), b2Body_GetWorldPointVelocity(firstBody, touch.point));
    contact.speed = std::max(0.0F, -(relative.x * manifold.normal.x + relative.y * manifold.normal.y)) * scale;

    ContactListener2D::Settings settings{.friction = material.friction, .restitution = material.restitution};
    simulation.getContactHandler()->adjust(contact, settings);
    material.friction = settings.friction;
    material.restitution = settings.restitution;
    return true;
}

// Box2D measures the points of a manifold it has not solved yet from the origin of the body of the first shape.
ContactFilter2D::Touch ContactFilter2D::deepest(b2ShapeId shapeA, const b2Manifold& manifold) {
    Touch touch{.point = manifold.points[0].anchorA, .separation = 0.0F};
    for (int index = 0; index < manifold.pointCount; ++index) {
        if (manifold.points[index].separation < touch.separation) {
            touch = {.point = manifold.points[index].anchorA, .separation = manifold.points[index].separation};
        }
    }

    touch.point = b2Add(b2Body_GetPosition(b2Shape_GetBody(shapeA)), touch.point);
    return touch;
}

// Returns whether a contact whose normal points from the platform to the other shape holds. It holds when the normal leans toward the open side of the platform and the other shape stood on the platform in the last step or was outside it at the start of this one, which the separation and the speed between them tell.
bool ContactFilter2D::holds(const Simulation2D& simulation, b2ShapeId platform, b2ShapeId other, math::Vec2 normal, const Touch& touch) {
    const auto found = simulation.getOneWayShapes().find(b2StoreShapeId(platform));
    if (found == simulation.getOneWayShapes().end()) {
        return true;
    }

    const b2BodyId otherBody = b2Shape_GetBody(other);
    if (simulation.isDroppingThrough(b2StoreBodyId(otherBody)) || math::Vec2::dot(normal, found->second.worldDirection) < Simulation2D::kOneWayThreshold) {
        return false;
    }

    const auto& standing = simulation.getContactFilter().standing;
    if (std::binary_search(standing.begin(), standing.end(), std::pair{b2StoreShapeId(platform), b2StoreShapeId(other)})) {
        return true;
    }

    if (touch.separation >= -Simulation2D::kOneWayDepth) {
        return true;
    }

    const b2Vec2 relative = b2Sub(b2Body_GetWorldPointVelocity(otherBody, touch.point), b2Body_GetWorldPointVelocity(b2Shape_GetBody(platform), touch.point));
    const float approach = -(relative.x * normal.x + relative.y * normal.y);
    return touch.separation + approach * simulation.getLastStep() >= -Simulation2D::kOneWayDepth;
}

} // namespace haylen::physics2d::box2d
