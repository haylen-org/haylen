#include "3d/physics/jolt/RayListCollector3D.hpp"

namespace haylen::physics3d::jolt {

void RayListCollector3D::AddHit(const JPH::RayCastResult& result) {
    hits.push_back(queries.makeHit(ray, result));
}

} // namespace haylen::physics3d::jolt
