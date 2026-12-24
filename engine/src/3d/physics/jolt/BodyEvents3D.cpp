#include "3d/physics/jolt/BodyEvents3D.hpp"

namespace haylen::physics3d::jolt {

Body3D::Events BodyEvents3D::get(JPH::uint64 userData) noexcept {
    return {
        .contact = (userData & kContact) != 0,
        .persist = (userData & kPersist) != 0,
        .hit = (userData & kHit) != 0,
        .sensor = (userData & kSensor) != 0,
        .sleep = (userData & kSleep) != 0,
    };
}

void BodyEvents3D::set(JPH::Body& body, const Body3D::Events& value) noexcept {
    JPH::uint64 bits = body.GetUserData() & ~kMask;
    bits |= value.contact ? kContact : 0;
    bits |= value.persist ? kPersist : 0;
    bits |= value.hit ? kHit : 0;
    bits |= value.sensor ? kSensor : 0;
    bits |= value.sleep ? kSleep : 0;
    body.SetUserData(bits);
}

} // namespace haylen::physics3d::jolt
