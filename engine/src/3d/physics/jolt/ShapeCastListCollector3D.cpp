#include "3d/physics/jolt/ShapeCastListCollector3D.hpp"

namespace haylen::physics3d::jolt {

void ShapeCastListCollector3D::AddHit(const JPH::ShapeCastResult& result) {
    hits.push_back(queries.makeHit(result, result.mFraction));
}

} // namespace haylen::physics3d::jolt
