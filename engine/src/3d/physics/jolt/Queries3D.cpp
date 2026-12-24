#include "3d/physics/jolt/Queries3D.hpp"

#include <Jolt/Physics/Body/Body.h>
#include <Jolt/Physics/Body/BodyLockInterface.h>
#include <Jolt/Physics/Collision/BroadPhase/BroadPhaseQuery.h>
#include <Jolt/Physics/Collision/CollidePointResult.h>
#include <Jolt/Physics/Collision/CollisionCollectorImpl.h>
#include <Jolt/Physics/Collision/NarrowPhaseQuery.h>
#include <Jolt/Physics/Collision/Shape/CompoundShape.h>
#include <Jolt/Physics/Collision/Shape/DecoratedShape.h>
#include <Jolt/Physics/Collision/Shape/SphereShape.h>

#include <algorithm>
#include <tuple>

#include "3d/physics/jolt/BodyCollector3D.hpp"
#include "3d/physics/jolt/ContactListCollector3D.hpp"
#include "3d/physics/jolt/Converter3D.hpp"
#include "3d/physics/jolt/IgnoredBodies3D.hpp"
#include "3d/physics/jolt/QueryFilter3D.hpp"
#include "3d/physics/jolt/RayListCollector3D.hpp"
#include "3d/physics/jolt/ShapeCastListCollector3D.hpp"
#include "3d/physics/jolt/ShapeListCollector3D.hpp"

namespace haylen::physics3d::jolt {

JPH::RRayCast Queries3D::toJolt(const math::Ray3D& ray) noexcept {
    return {Converter3D::toJolt(ray.origin), Converter3D::toJolt(ray.direction * ray.length)};
}

JPH::RMat44 Queries3D::toJolt(const Body3D::Transform& transform) noexcept {
    return JPH::RMat44::sRotationTranslation(Converter3D::toJolt(transform.rotation), Converter3D::toJolt(transform.position));
}

std::optional<std::uint32_t> Queries3D::childOf(const JPH::Body& body, const JPH::SubShapeID& subShape) {
    const JPH::Shape* shape = body.GetShape();
    while (shape->GetType() == JPH::EShapeType::Decorated) {
        shape = dynamic_cast<const JPH::DecoratedShape&>(*shape).GetInnerShape();
    }

    if (shape->GetType() != JPH::EShapeType::Compound) {
        return std::nullopt;
    }

    JPH::SubShapeID remainder;
    return dynamic_cast<const JPH::CompoundShape&>(*shape).GetSubShapeIndexFromID(subShape, remainder);
}

Simulation3D::Hit Queries3D::makeHit(const JPH::RRayCast& ray, const JPH::RayCastResult& result) const {
    const JPH::Body& body = *system.GetBodyLockInterfaceNoLock().TryGetBody(result.mBodyID);
    const JPH::RVec3 point = ray.GetPointOnRay(result.mFraction);
    return {
        .body = Converter3D::fromJoltBody(result.mBodyID),
        .point = Converter3D::fromJolt(point),
        .normal = Converter3D::fromJolt(body.GetWorldSpaceSurfaceNormal(result.mSubShapeID2, point)),
        .fraction = result.mFraction,
        .child = childOf(body, result.mSubShapeID2),
    };
}

// The axis of a hit points from the shape into the body, so the normal of the surface that faces the shape points the other way. Shapes that only touch have no axis, and their normal is zero.
Simulation3D::Hit Queries3D::makeHit(const JPH::CollideShapeResult& result, float fraction) const {
    const JPH::Body& body = *system.GetBodyLockInterfaceNoLock().TryGetBody(result.mBodyID2);
    return {
        .body = Converter3D::fromJoltBody(result.mBodyID2),
        .point = Converter3D::fromJolt(result.mContactPointOn2),
        .normal = Converter3D::fromJolt((-result.mPenetrationAxis).NormalizedOr(JPH::Vec3::sZero())),
        .fraction = fraction,
        .depth = result.mPenetrationDepth,
        .child = childOf(body, result.mSubShapeID2),
    };
}

void Queries3D::sortHits(std::vector<Simulation3D::Hit>& hits) {
    std::ranges::sort(hits, {}, [](const Simulation3D::Hit& hit) { return std::tuple(hit.fraction, hit.body, hit.child); });
}

void Queries3D::sortBodies(std::vector<Simulation3D::BodyId>& bodies) {
    std::ranges::sort(bodies);
    const auto repeated = std::ranges::unique(bodies);
    bodies.erase(repeated.begin(), repeated.end());
}

std::optional<Simulation3D::Hit> Queries3D::castRay(const math::Ray3D& ray, Simulation3D::Collect collect, const Simulation3D::QueryFilter& filter) const {
    const JPH::RRayCast cast = toJolt(ray);
    const QueryFilter3D layerFilter(layers, filter.mask, filter.sensors);
    const IgnoredBodies3D bodyFilter(filter.ignored);
    const JPH::RayCastSettings settings;
    if (collect == Simulation3D::Collect::Any) {
        JPH::AnyHitCollisionCollector<JPH::CastRayCollector> collector;
        system.GetNarrowPhaseQueryNoLock().CastRay(cast, settings, collector, {}, layerFilter, bodyFilter);
        return collector.HadHit() ? std::optional(makeHit(cast, collector.mHit)) : std::nullopt;
    }

    JPH::ClosestHitCollisionCollector<JPH::CastRayCollector> collector;
    system.GetNarrowPhaseQueryNoLock().CastRay(cast, settings, collector, {}, layerFilter, bodyFilter);
    return collector.HadHit() ? std::optional(makeHit(cast, collector.mHit)) : std::nullopt;
}

void Queries3D::castRayAll(const math::Ray3D& ray, const Simulation3D::QueryFilter& filter, std::vector<Simulation3D::Hit>& hits) const {
    hits.clear();
    const JPH::RRayCast cast = toJolt(ray);
    const QueryFilter3D layerFilter(layers, filter.mask, filter.sensors);
    const IgnoredBodies3D bodyFilter(filter.ignored);
    RayListCollector3D collector(*this, cast, hits);
    system.GetNarrowPhaseQueryNoLock().CastRay(cast, JPH::RayCastSettings{}, collector, {}, layerFilter, bodyFilter);
    sortHits(hits);
}

std::optional<Simulation3D::Hit> Queries3D::castShape(const JPH::Shape& shape, const Body3D::Transform& start, math::Vec3 motion, Simulation3D::Collect collect, const Simulation3D::QueryFilter& filter) const {
    const JPH::RShapeCast cast = JPH::RShapeCast::sFromWorldTransform(&shape, JPH::Vec3::sOne(), toJolt(start), Converter3D::toJolt(motion));
    const QueryFilter3D layerFilter(layers, filter.mask, filter.sensors);
    const IgnoredBodies3D bodyFilter(filter.ignored);
    const JPH::ShapeCastSettings settings;
    if (collect == Simulation3D::Collect::Any) {
        JPH::AnyHitCollisionCollector<JPH::CastShapeCollector> collector;
        system.GetNarrowPhaseQueryNoLock().CastShape(cast, settings, JPH::RVec3::sZero(), collector, {}, layerFilter, bodyFilter);
        return collector.HadHit() ? std::optional(makeHit(collector.mHit, collector.mHit.mFraction)) : std::nullopt;
    }

    JPH::ClosestHitCollisionCollector<JPH::CastShapeCollector> collector;
    system.GetNarrowPhaseQueryNoLock().CastShape(cast, settings, JPH::RVec3::sZero(), collector, {}, layerFilter, bodyFilter);
    return collector.HadHit() ? std::optional(makeHit(collector.mHit, collector.mHit.mFraction)) : std::nullopt;
}

void Queries3D::castShapeAll(const JPH::Shape& shape, const Body3D::Transform& start, math::Vec3 motion, const Simulation3D::QueryFilter& filter, std::vector<Simulation3D::Hit>& hits) const {
    hits.clear();
    const JPH::RShapeCast cast = JPH::RShapeCast::sFromWorldTransform(&shape, JPH::Vec3::sOne(), toJolt(start), Converter3D::toJolt(motion));
    const QueryFilter3D layerFilter(layers, filter.mask, filter.sensors);
    const IgnoredBodies3D bodyFilter(filter.ignored);
    ShapeCastListCollector3D collector(*this, hits);
    system.GetNarrowPhaseQueryNoLock().CastShape(cast, JPH::ShapeCastSettings{}, JPH::RVec3::sZero(), collector, {}, layerFilter, bodyFilter);
    sortHits(hits);
}

void Queries3D::collideShape(const JPH::Shape& shape, const Body3D::Transform& transform, const Simulation3D::QueryFilter& filter, std::vector<Simulation3D::Hit>& hits) const {
    hits.clear();
    const QueryFilter3D layerFilter(layers, filter.mask, filter.sensors);
    const IgnoredBodies3D bodyFilter(filter.ignored);
    ShapeListCollector3D collector(*this, hits);
    const JPH::RMat44 center = toJolt(transform).PreTranslated(shape.GetCenterOfMass());
    system.GetNarrowPhaseQueryNoLock().CollideShape(&shape, JPH::Vec3::sOne(), center, JPH::CollideShapeSettings{}, JPH::RVec3::sZero(), collector, {}, layerFilter, bodyFilter);
}

// The faces of the shapes come with each hit, and the parts within the speculative distance of the bodies of the world come too, so the points of a face that rests on another hold it still as the contacts of bodies do. The points are sorted, so the solver meets them in one order whatever order the broad phase holds the bodies in.
void Queries3D::collideContacts(const JPH::Shape& shape, const Body3D::Transform& transform, const Simulation3D::QueryFilter& filter, std::vector<Simulation3D::Hit>& hits) const {
    hits.clear();
    const JPH::PhysicsSettings& physics = system.GetPhysicsSettings();
    const QueryFilter3D layerFilter(layers, filter.mask, filter.sensors);
    const IgnoredBodies3D bodyFilter(filter.ignored);
    const JPH::RMat44 center = toJolt(transform).PreTranslated(shape.GetCenterOfMass());
    ContactListCollector3D collector(*this, JPH::Vec3(center.GetTranslation()), physics.mSpeculativeContactDistance + physics.mManifoldTolerance, hits);
    JPH::CollideShapeSettings settings;
    settings.mCollectFacesMode = JPH::ECollectFacesMode::CollectFaces;
    settings.mMaxSeparationDistance = physics.mSpeculativeContactDistance;
    system.GetNarrowPhaseQueryNoLock().CollideShape(&shape, JPH::Vec3::sOne(), center, settings, JPH::RVec3::sZero(), collector, {}, layerFilter, bodyFilter);
    std::ranges::sort(hits, {}, [](const Simulation3D::Hit& hit) { return std::tuple(hit.body, hit.child, hit.point.x, hit.point.y, hit.point.z, hit.depth); });
}

void Queries3D::collidePoint(math::Vec3 point, const Simulation3D::QueryFilter& filter, std::vector<Simulation3D::BodyId>& bodies) const {
    bodies.clear();
    const QueryFilter3D layerFilter(layers, filter.mask, filter.sensors);
    const IgnoredBodies3D bodyFilter(filter.ignored);
    BodyCollector3D<JPH::CollidePointCollector> collector(bodyFilter, bodies);
    system.GetNarrowPhaseQueryNoLock().CollidePoint(Converter3D::toJolt(point), collector, {}, layerFilter, bodyFilter);
    sortBodies(bodies);
}

// The sphere lives on the stack for the one query, so it takes no reference count.
void Queries3D::collideSphere(const math::Sphere3D& sphere, const Simulation3D::QueryFilter& filter, std::vector<Simulation3D::BodyId>& bodies) const {
    bodies.clear();
    JPH::SphereShape shape(sphere.radius);
    shape.SetEmbedded();
    const QueryFilter3D layerFilter(layers, filter.mask, filter.sensors);
    const IgnoredBodies3D bodyFilter(filter.ignored);
    BodyCollector3D<JPH::CollideShapeCollector> collector(bodyFilter, bodies);
    const JPH::RMat44 center = JPH::RMat44::sTranslation(Converter3D::toJolt(sphere.center));
    system.GetNarrowPhaseQueryNoLock().CollideShape(&shape, JPH::Vec3::sOne(), center, JPH::CollideShapeSettings{}, JPH::RVec3::sZero(), collector, {}, layerFilter, bodyFilter);
    sortBodies(bodies);
}

void Queries3D::overlapBounds(const math::Box3D& box, const Simulation3D::QueryFilter& filter, std::vector<Simulation3D::BodyId>& bodies) const {
    bodies.clear();
    const QueryFilter3D layerFilter(layers, filter.mask, filter.sensors);
    const IgnoredBodies3D bodyFilter(filter.ignored);
    BodyCollector3D<JPH::CollideShapeBodyCollector> collector(bodyFilter, bodies);
    system.GetBroadPhaseQuery().CollideAABox(JPH::AABox(Converter3D::toJolt(box.min), Converter3D::toJolt(box.max)), collector, {}, layerFilter);
    sortBodies(bodies);
}

} // namespace haylen::physics3d::jolt
