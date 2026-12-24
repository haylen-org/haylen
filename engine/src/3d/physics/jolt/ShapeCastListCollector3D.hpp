#pragma once

#include <Jolt/Jolt.h>

#include <Jolt/Physics/Collision/CollisionCollector.h>
#include <Jolt/Physics/Collision/Shape/Shape.h>
#include <Jolt/Physics/Collision/ShapeCast.h>

#include <vector>

#include "3d/physics/jolt/Queries3D.hpp"

namespace haylen::physics3d::jolt {

// Gathers every hit of a moving shape into the list of the engine as Jolt finds them.
class ShapeCastListCollector3D final : public JPH::CastShapeCollector {
  public:
    ShapeCastListCollector3D(const Queries3D& owner, std::vector<Simulation3D::Hit>& list) noexcept : queries(owner), hits(list) {}

    void AddHit(const JPH::ShapeCastResult& result) override;

  private:
    const Queries3D& queries;
    std::vector<Simulation3D::Hit>& hits;
};

} // namespace haylen::physics3d::jolt
