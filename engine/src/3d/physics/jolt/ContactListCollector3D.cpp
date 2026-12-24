#include "3d/physics/jolt/ContactListCollector3D.hpp"

#include <Jolt/Physics/Collision/ContactListener.h>
#include <Jolt/Physics/Collision/ManifoldBetweenTwoFaces.h>

#include "3d/physics/jolt/Converter3D.hpp"

namespace haylen::physics3d::jolt {

// The points come out in the space of the query, which has no base offset, so they are the points of the world. The pruning weighs each point by its arm around the center of the shape, so the points move around that center while it picks them. A hit without an axis only touches, so it has no direction to push along and gives no point.
void ContactListCollector3D::AddHit(const JPH::CollideShapeResult& result) {
    const JPH::Vec3 axis = result.mPenetrationAxis.NormalizedOr(JPH::Vec3::sZero());
    if (axis.IsNearZero()) {
        return;
    }

    JPH::ContactPoints onShape;
    JPH::ContactPoints onBody;
    JPH::ManifoldBetweenTwoFaces(result.mContactPointOn1, result.mContactPointOn2, axis, distance, result.mShape1Face, result.mShape2Face, onShape, onBody JPH_IF_DEBUG_RENDERER(, JPH::RVec3::sZero()));
    if (onShape.size() > kMaxPoints) {
        for (JPH::ContactPoints::size_type point = 0; point < onShape.size(); ++point) {
            onShape[point] -= center;
            onBody[point] -= center;
        }

        JPH::PruneContactPoints(axis, onShape, onBody JPH_IF_DEBUG_RENDERER(, JPH::RVec3::sZero()));
        for (JPH::ContactPoints::size_type point = 0; point < onShape.size(); ++point) {
            onShape[point] += center;
            onBody[point] += center;
        }
    }

    Simulation3D::Hit hit = queries.makeHit(result, 0.0F);
    for (JPH::ContactPoints::size_type point = 0; point < onShape.size(); ++point) {
        hit.point = Converter3D::fromJolt(onBody[point]);
        hit.depth = (onShape[point] - onBody[point]).Dot(axis);
        hits.push_back(hit);
    }
}

} // namespace haylen::physics3d::jolt
