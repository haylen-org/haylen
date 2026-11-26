#include "3d/physics/jolt/IgnoredBodies3D.hpp"

#include <algorithm>

namespace haylen::physics3d::jolt {

bool IgnoredBodies3D::ShouldCollide(const JPH::BodyID& body) const {
    return std::ranges::find(ignored, body.GetIndexAndSequenceNumber()) == ignored.end();
}

} // namespace haylen::physics3d::jolt
