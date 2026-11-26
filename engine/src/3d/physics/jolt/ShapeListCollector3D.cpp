#include "3d/physics/jolt/ShapeListCollector3D.hpp"

namespace haylen::physics3d::jolt {

void ShapeListCollector3D::AddHit(const JPH::CollideShapeResult& result) {
    hits.push_back(queries.makeHit(result, 0.0F));
}

} // namespace haylen::physics3d::jolt
