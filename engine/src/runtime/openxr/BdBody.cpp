#include "runtime/openxr/BdBody.hpp"

#include "gpu/openxr/Results.hpp"

namespace haylen::platform::openxr {

bool BdBody::isOffered(const Instance& instance, XrSystemId system) {
    return instance.hasExtension(XR_BD_BODY_TRACKING_EXTENSION_NAME) && instance.readProperties<XrSystemBodyTrackingPropertiesBD>(system, XR_TYPE_SYSTEM_BODY_TRACKING_PROPERTIES_BD).supportsBodyTracking == XR_TRUE;
}

BdBody::BdBody(const Instance& instance, XrSession session) {
    instance.findFunction("xrCreateBodyTrackerBD", createTracker, "find the functions of its body tracking");
    instance.findFunction("xrDestroyBodyTrackerBD", destroyTracker, "find the functions of its body tracking");
    instance.findFunction("xrLocateBodyJointsBD", locateJoints, "find the functions of its body tracking");

    const XrBodyTrackerCreateInfoBD info{.type = XR_TYPE_BODY_TRACKER_CREATE_INFO_BD, .next = nullptr, .jointSet = XR_BODY_JOINT_SET_FULL_BODY_JOINTS_BD};
    gpu::openxr::Results::check(createTracker(session, &info, &tracker), "track the body");
}

BdBody::~BdBody() {
    if (tracker != XR_NULL_HANDLE) {
        destroyTracker(tracker);
    }
}

bool BdBody::locate(XrSpace space, XrTime time, Joints& joints) {
    const XrBodyJointsLocateInfoBD info{.type = XR_TYPE_BODY_JOINTS_LOCATE_INFO_BD, .next = nullptr, .baseSpace = space, .time = time};
    XrBodyJointLocationsBD located{.type = XR_TYPE_BODY_JOINT_LOCATIONS_BD, .next = nullptr, .allJointPosesTracked = XR_FALSE, .jointLocationCount = XR_BODY_JOINT_COUNT_BD, .jointLocations = locations.data()};
    gpu::openxr::Results::check(locateJoints(tracker, &info, &located), "locate the joints of the body");

    for (std::size_t index = 0; index < joints.size(); ++index) {
        const XrBodyJointLocationBD& location = locations[kJoints[index]];
        joints[index] = toJoint(location.locationFlags, location.pose, 1.0F);
    }

    return true;
}

} // namespace haylen::platform::openxr
