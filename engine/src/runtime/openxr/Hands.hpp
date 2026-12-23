#pragma once

#include <openxr/openxr.h>

#include <array>
#include <vector>

#include "haylen/contract/HaylenContract.h"
#include "haylen/xr/SessionClient.hpp"
#include "haylen/xr/TrackingClient.hpp"
#include "runtime/openxr/Instance.hpp"

namespace haylen::platform::openxr {

// The hands of a session through `XR_EXT_hand_tracking`, whose 26 joints follow the order of the joints of the engine, the palm first. In every frame it publishes each hand that the runtime tracks with its joints, its pinch and the aim of the controller of that hand where it has one, and takes out each hand that the runtime lost.
class Hands final {
  public:
    // Makes a tracker for each hand. Throws `std::runtime_error` with a sentence for a runtime that refuses them.
    Hands(const Instance& instance, XrSession session);
    ~Hands();

    Hands(const Hands&) = delete;
    Hands& operator=(const Hands&) = delete;

    // Publishes the hands at the moment that the frame shows, in the space of the session.
    void publish(const haylen::xr::TrackingClient& tracking, XrSpace space, XrTime time, const std::array<haylen::xr::SessionClient::Location, 2>& aims);

    // Takes out the hands that it published, such as when the session stops running.
    void drop(const haylen::xr::TrackingClient& tracking) noexcept;

  private:
    PFN_xrCreateHandTrackerEXT createTracker = nullptr;
    PFN_xrDestroyHandTrackerEXT destroyTracker = nullptr;
    PFN_xrLocateHandJointsEXT locateJoints = nullptr;
    std::array<XrHandTrackerEXT, 2> trackers{XR_NULL_HANDLE, XR_NULL_HANDLE};
    std::array<bool, 2> published{};
    std::array<XrHandJointLocationEXT, XR_HAND_JOINT_COUNT_EXT> locations{};
    std::vector<HaylenXrTrackingJoint> joints;
};

} // namespace haylen::platform::openxr
