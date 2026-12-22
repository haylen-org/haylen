#include "runtime/openxr/Hands.hpp"

#include "gpu/openxr/Results.hpp"
#include "haylen/xr/Hand.hpp"
#include "runtime/openxr/Conversions.hpp"
#include "runtime/openxr/Profiles.hpp"

namespace haylen::platform::openxr {

Hands::Hands(XrInstance instance, XrSession session) : joints(haylen::xr::Hand::kJoints) {
    static_assert(XR_HAND_JOINT_COUNT_EXT == haylen::xr::Hand::kJoints);
    gpu::openxr::Results::check(xrGetInstanceProcAddr(instance, "xrCreateHandTrackerEXT", reinterpret_cast<PFN_xrVoidFunction*>(&createTracker)), "find the functions of its hand tracking");
    gpu::openxr::Results::check(xrGetInstanceProcAddr(instance, "xrDestroyHandTrackerEXT", reinterpret_cast<PFN_xrVoidFunction*>(&destroyTracker)), "find the functions of its hand tracking");
    gpu::openxr::Results::check(xrGetInstanceProcAddr(instance, "xrLocateHandJointsEXT", reinterpret_cast<PFN_xrVoidFunction*>(&locateJoints)), "find the functions of its hand tracking");

    const std::array<XrHandEXT, 2> hands{XR_HAND_LEFT_EXT, XR_HAND_RIGHT_EXT};
    for (std::size_t index = 0; index < hands.size(); ++index) {
        const XrHandTrackerCreateInfoEXT info{.type = XR_TYPE_HAND_TRACKER_CREATE_INFO_EXT, .next = nullptr, .hand = hands[index], .handJointSet = XR_HAND_JOINT_SET_DEFAULT_EXT};
        gpu::openxr::Results::check(createTracker(session, &info, &trackers[index]), "track the hands");
    }
}

Hands::~Hands() {
    for (XrHandTrackerEXT tracker : trackers) {
        if (tracker != XR_NULL_HANDLE) {
            destroyTracker(tracker);
        }
    }
}

void Hands::publish(const haylen::xr::TrackingClient& tracking, XrSpace space, XrTime time, const std::array<haylen::xr::SessionClient::Location, 2>& aims) {
    for (std::size_t index = 0; index < trackers.size(); ++index) {
        XrHandJointLocationsEXT located{.type = XR_TYPE_HAND_JOINT_LOCATIONS_EXT, .next = nullptr, .isActive = XR_FALSE, .jointCount = XR_HAND_JOINT_COUNT_EXT, .jointLocations = locations.data()};
        const XrHandJointsLocateInfoEXT info{.type = XR_TYPE_HAND_JOINTS_LOCATE_INFO_EXT, .next = nullptr, .baseSpace = space, .time = time};
        gpu::openxr::Results::check(locateJoints(trackers[index], &info, &located), "locate the joints of a hand");
        if (located.isActive == XR_FALSE) {
            if (published[index]) {
                tracking.removeHand(Profiles::kHandedness[index]);
                published[index] = false;
            }

            continue;
        }

        for (std::size_t joint = 0; joint < joints.size(); ++joint) {
            const XrHandJointLocationEXT& location = locations[joint];
            joints[joint] = haylen::xr::TrackingClient::Joint::toC({.location = Conversions::toLocation(location.locationFlags, location.pose), .radius = location.radius});
        }

        const float pinch = Conversions::getPinch(locations[XR_HAND_JOINT_THUMB_TIP_EXT], locations[XR_HAND_JOINT_INDEX_TIP_EXT]);
        tracking.setHand({.handedness = Profiles::kHandedness[index], .pinch = pinch, .aim = aims[index]}, joints);
        published[index] = true;
    }
}

void Hands::drop(const haylen::xr::TrackingClient& tracking) noexcept {
    for (std::size_t index = 0; index < published.size(); ++index) {
        if (published[index]) {
            tracking.removeHand(Profiles::kHandedness[index]);
            published[index] = false;
        }
    }
}

} // namespace haylen::platform::openxr
