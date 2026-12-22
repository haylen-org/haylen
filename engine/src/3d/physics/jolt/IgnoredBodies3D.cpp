#include "3d/physics/jolt/IgnoredBodies3D.hpp"

#include <algorithm>

#include "3d/physics/jolt/Converter.hpp"

namespace haylen::physics3d::jolt {

bool IgnoredBodies3D::ShouldCollide(const JPH::BodyID& body) const {
    return std::ranges::find(ignored, Converter::fromJoltBody(body)) == ignored.end();
}

} // namespace haylen::physics3d::jolt
