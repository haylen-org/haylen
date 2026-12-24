#pragma once

#include <Jolt/Jolt.h>

#include <Jolt/Physics/Collision/CastResult.h>
#include <Jolt/Physics/Collision/CollisionCollector.h>
#include <Jolt/Physics/Collision/RayCast.h>
#include <Jolt/Physics/Collision/Shape/Shape.h>

#include <vector>

#include "3d/physics/jolt/Queries3D.hpp"

namespace haylen::physics3d::jolt {

// Gathers every hit of a ray into the list of the engine as Jolt finds them.
class RayListCollector3D final : public JPH::CastRayCollector {
  public:
    RayListCollector3D(const Queries3D& owner, const JPH::RRayCast& cast, std::vector<Simulation3D::Hit>& list) noexcept : queries(owner), ray(cast), hits(list) {}

    void AddHit(const JPH::RayCastResult& result) override;

  private:
    const Queries3D& queries;
    const JPH::RRayCast& ray;
    std::vector<Simulation3D::Hit>& hits;
};

} // namespace haylen::physics3d::jolt
