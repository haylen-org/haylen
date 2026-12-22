#include "runtime/openxr/SpaceAnchors.hpp"

#include <algorithm>
#include <string>
#include <utility>

#include "gpu/openxr/Results.hpp"
#include "haylen/core/ContractError.hpp"
#include "runtime/openxr/Conversions.hpp"

namespace haylen::platform::openxr {

SpaceAnchors::SpaceAnchors(const Instance& instance, XrSession owner) : session(owner) {
    gpu::openxr::Results::check(xrGetInstanceProcAddr(instance.get(), "xrCreateSpatialAnchorMSFT", reinterpret_cast<PFN_xrVoidFunction*>(&createAnchor)), "find the functions of its anchors");
    gpu::openxr::Results::check(xrGetInstanceProcAddr(instance.get(), "xrCreateSpatialAnchorSpaceMSFT", reinterpret_cast<PFN_xrVoidFunction*>(&createSpace)), "find the functions of its anchors");
    gpu::openxr::Results::check(xrGetInstanceProcAddr(instance.get(), "xrDestroySpatialAnchorMSFT", reinterpret_cast<PFN_xrVoidFunction*>(&destroyAnchor)), "find the functions of its anchors");
}

// The space of an anchor goes before the anchor it follows.
SpaceAnchors::~SpaceAnchors() {
    for (Entry& entry : entries) {
        entry.space.reset();
        destroyAnchor(entry.anchor);
    }
}

std::uint64_t SpaceAnchors::add(const haylen::xr::SessionClient::Pose& pose, XrSpace base, XrTime time) {
    const XrSpatialAnchorCreateInfoMSFT anchorInfo{.type = XR_TYPE_SPATIAL_ANCHOR_CREATE_INFO_MSFT, .next = nullptr, .space = base, .pose = Conversions::toXrPose(pose), .time = time};
    XrSpatialAnchorMSFT anchor = XR_NULL_HANDLE;
    gpu::openxr::Results::check(createAnchor(session, &anchorInfo, &anchor), "fix an anchor to the world");

    const XrSpatialAnchorSpaceCreateInfoMSFT spaceInfo{.type = XR_TYPE_SPATIAL_ANCHOR_SPACE_CREATE_INFO_MSFT, .next = nullptr, .anchor = anchor, .poseInAnchorSpace = Conversions::kIdentity};
    XrSpace space = XR_NULL_HANDLE;
    const XrResult made = createSpace(session, &spaceInfo, &space);
    if (XR_FAILED(made)) {
        destroyAnchor(anchor);
        gpu::openxr::Results::check(made, "make the space of an anchor");
    }

    entries.push_back({.id = nextAnchor, .anchor = anchor, .space = Handle<XrSpace, &xrDestroySpace>(space), .location = {.tracked = true, .pose = pose}});
    return nextAnchor++;
}

void SpaceAnchors::remove(std::uint64_t anchor) {
    const auto found = std::ranges::find(entries, anchor, &Entry::id);
    if (found == entries.end()) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, "The session of OpenXR has no anchor " + std::to_string(anchor) + ".");
    }

    found->space.reset();
    destroyAnchor(found->anchor);
    entries.erase(found);
}

// An anchor that the runtime does not know where it is keeps the pose that it had last.
void SpaceAnchors::publish(const haylen::xr::TrackingClient& tracking, XrSpace base, XrTime time) {
    constexpr XrSpaceLocationFlags kKnown = XR_SPACE_LOCATION_POSITION_VALID_BIT | XR_SPACE_LOCATION_ORIENTATION_VALID_BIT;
    for (Entry& entry : entries) {
        XrSpaceLocation located{.type = XR_TYPE_SPACE_LOCATION, .next = nullptr, .locationFlags = 0, .pose = Conversions::kIdentity};
        gpu::openxr::Results::check(xrLocateSpace(entry.space.get(), base, time, &located), "locate an anchor");
        const bool known = (located.locationFlags & kKnown) == kKnown;
        entry.location = known ? Conversions::toLocation(located.locationFlags, located.pose) : haylen::xr::SessionClient::Location{.tracked = false, .pose = entry.location.pose};
        tracking.setAnchor({.id = entry.id, .location = entry.location});
    }
}

} // namespace haylen::platform::openxr
