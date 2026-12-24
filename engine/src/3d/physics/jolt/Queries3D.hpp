#pragma once

#include <Jolt/Jolt.h>

#include <Jolt/Physics/Collision/CastResult.h>
#include <Jolt/Physics/Collision/CollideShape.h>
#include <Jolt/Physics/Collision/RayCast.h>
#include <Jolt/Physics/Collision/ShapeCast.h>
#include <Jolt/Physics/PhysicsSystem.h>

#include <cstdint>
#include <optional>
#include <vector>

#include "3d/physics/jolt/Layers3D.hpp"
#include "haylen/3d/physics/Simulation3D.hpp"

namespace haylen::physics3d::jolt {

// The queries of a world of Jolt. They read the physics system without locks, since the world runs them only while nothing changes it, so the threads of a batch share them.
class Queries3D final {
  public:
    Queries3D(const JPH::PhysicsSystem& physics, const Layers3D& bodyLayers) noexcept : system(physics), layers(bodyLayers) {}

    [[nodiscard]] std::optional<Simulation3D::Hit> castRay(const math::Ray3D& ray, Simulation3D::Collect collect, const Simulation3D::QueryFilter& filter) const;
    void castRayAll(const math::Ray3D& ray, const Simulation3D::QueryFilter& filter, std::vector<Simulation3D::Hit>& hits) const;
    [[nodiscard]] std::optional<Simulation3D::Hit> castShape(const JPH::Shape& shape, const Body3D::Transform& start, math::Vec3 motion, Simulation3D::Collect collect, const Simulation3D::QueryFilter& filter) const;
    void castShapeAll(const JPH::Shape& shape, const Body3D::Transform& start, math::Vec3 motion, const Simulation3D::QueryFilter& filter, std::vector<Simulation3D::Hit>& hits) const;
    void collideShape(const JPH::Shape& shape, const Body3D::Transform& transform, const Simulation3D::QueryFilter& filter, std::vector<Simulation3D::Hit>& hits) const;
    void collideContacts(const JPH::Shape& shape, const Body3D::Transform& transform, const Simulation3D::QueryFilter& filter, std::vector<Simulation3D::Hit>& hits) const;
    void collidePoint(math::Vec3 point, const Simulation3D::QueryFilter& filter, std::vector<Simulation3D::BodyId>& bodies) const;
    void collideSphere(const math::Sphere3D& sphere, const Simulation3D::QueryFilter& filter, std::vector<Simulation3D::BodyId>& bodies) const;
    void overlapBounds(const math::Box3D& box, const Simulation3D::QueryFilter& filter, std::vector<Simulation3D::BodyId>& bodies) const;

    // Turns the hit of a ray or a shape on a body into the hit of the engine, with the normal of the surface and the part of a compound that it hit.
    [[nodiscard]] Simulation3D::Hit makeHit(const JPH::RRayCast& ray, const JPH::RayCastResult& result) const;
    [[nodiscard]] Simulation3D::Hit makeHit(const JPH::CollideShapeResult& result, float fraction) const;

  private:
    // The index of the part of a compound that a sub shape of the body belongs to, through the shapes that move, turn or scale it.
    [[nodiscard]] static std::optional<std::uint32_t> childOf(const JPH::Body& body, const JPH::SubShapeID& subShape);

    [[nodiscard]] static JPH::RRayCast toJolt(const math::Ray3D& ray) noexcept;
    [[nodiscard]] static JPH::RMat44 toJolt(const Body3D::Transform& transform) noexcept;

    // Sorts the hits from the start of their cast, and the bodies by their ids without repeats.
    static void sortHits(std::vector<Simulation3D::Hit>& hits);
    static void sortBodies(std::vector<Simulation3D::BodyId>& bodies);

    const JPH::PhysicsSystem& system;
    const Layers3D& layers;
};

} // namespace haylen::physics3d::jolt
