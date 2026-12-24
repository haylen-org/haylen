#pragma once

#include <Jolt/Jolt.h>

#include <Jolt/Physics/Collision/CollideShape.h>
#include <Jolt/Physics/Collision/CollisionCollector.h>
#include <Jolt/Physics/Collision/Shape/Shape.h>

#include <vector>

#include "3d/physics/jolt/Queries3D.hpp"

namespace haylen::physics3d::jolt {

// Gathers every overlap of a shape that stands still into the list of the engine as Jolt finds them.
class ShapeListCollector3D final : public JPH::CollideShapeCollector {
  public:
    ShapeListCollector3D(const Queries3D& owner, std::vector<Simulation3D::Hit>& list) noexcept : queries(owner), hits(list) {}

    void AddHit(const JPH::CollideShapeResult& result) override;

  private:
    const Queries3D& queries;
    std::vector<Simulation3D::Hit>& hits;
};

} // namespace haylen::physics3d::jolt
