#pragma once

#include <Jolt/Jolt.h>

#include <Jolt/Physics/Collision/CollideShape.h>
#include <Jolt/Physics/Collision/CollisionCollector.h>

#include <cstddef>
#include <vector>

#include "3d/physics/jolt/Queries3D.hpp"

namespace haylen::physics3d::jolt {

// Gathers the points where a shape that stands still touches the parts of the bodies it overlaps, as the solver of contacts of Jolt finds them: the faces of the shape and of the part that touch clip each other into a manifold, which keeps at most four points, each with its own depth along the normal of the pair.
class ContactListCollector3D final : public JPH::CollideShapeCollector {
  public:
    // The center is the center of mass of the shape in the world, around which the manifold keeps the points that hold it best.
    ContactListCollector3D(const Queries3D& owner, JPH::Vec3 shapeCenter, float contactDistance, std::vector<Simulation3D::Hit>& list) noexcept : queries(owner), center(shapeCenter), distance(contactDistance), hits(list) {}

    void AddHit(const JPH::CollideShapeResult& result) override;

  private:
    // The points of a manifold that hold a face at rest on another, as the bodies of Jolt keep them.
    static constexpr std::size_t kMaxPoints = 4;

    const Queries3D& queries;
    JPH::Vec3 center;
    float distance = 0.0F;
    std::vector<Simulation3D::Hit>& hits;
};

} // namespace haylen::physics3d::jolt
