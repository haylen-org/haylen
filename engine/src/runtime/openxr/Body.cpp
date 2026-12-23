#include "runtime/openxr/Body.hpp"

#include <algorithm>

#include "runtime/openxr/BdBody.hpp"
#include "runtime/openxr/Conversions.hpp"
#include "runtime/openxr/FbBody.hpp"
#include "runtime/openxr/HtcBody.hpp"

namespace haylen::platform::openxr {

bool Body::isOffered(const Instance& instance, XrSystemId system) {
    return FbBody::isOffered(instance, system) || BdBody::isOffered(instance, system) || HtcBody::isOffered(instance, system);
}

std::unique_ptr<Body> Body::make(const Instance& instance, XrSystemId system, XrSession session) {
    if (FbBody::isOffered(instance, system)) {
        return std::make_unique<FbBody>(instance, system, session);
    }

    if (BdBody::isOffered(instance, system)) {
        return std::make_unique<BdBody>(instance, session);
    }

    if (HtcBody::isOffered(instance, system)) {
        return std::make_unique<HtcBody>(instance, session);
    }

    return nullptr;
}

void Body::publish(const haylen::xr::TrackingClient& tracking, XrSpace space, XrTime time) {
    const bool followed = locate(space, time, located) && std::ranges::any_of(located, [](const haylen::xr::TrackingClient::BodyJoint& joint) { return joint.location.tracked; });
    if (!followed) {
        drop(tracking);
        return;
    }

    sent.clear();
    for (const haylen::xr::TrackingClient::BodyJoint& joint : located) {
        sent.push_back(haylen::xr::TrackingClient::BodyJoint::toC(joint));
    }

    tracking.setBody(sent);
    published = true;
}

void Body::drop(const haylen::xr::TrackingClient& tracking) noexcept {
    if (published) {
        tracking.removeBody();
        published = false;
    }
}

haylen::xr::TrackingClient::BodyJoint Body::toJoint(XrSpaceLocationFlags flags, const XrPosef& pose, float confidence) noexcept {
    constexpr XrSpaceLocationFlags kValid = XR_SPACE_LOCATION_POSITION_VALID_BIT | XR_SPACE_LOCATION_ORIENTATION_VALID_BIT;
    if ((flags & kValid) != kValid) {
        return {};
    }

    const bool guessed = !Conversions::toLocation(flags, pose).tracked;
    return {.location = {.tracked = true, .pose = Conversions::toPose(pose)}, .confidence = guessed ? 0.0F : std::clamp(confidence, 0.0F, 1.0F)};
}

} // namespace haylen::platform::openxr
