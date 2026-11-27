#include "3d/physics/jolt/InnerBodies3D.hpp"

namespace haylen::physics3d::jolt {

void InnerBodies3D::mark(JPH::Body& body) noexcept {
    body.SetUserData(body.GetUserData() | kMark);
}

bool InnerBodies3D::ShouldCollideLocked(const JPH::Body& body) const {
    return (body.GetUserData() & kMark) == 0;
}

} // namespace haylen::physics3d::jolt
